import json
from pathlib import Path
import xml.etree.ElementTree as ET

from gtest_failures import assertion_signatures


def mismatch_signatures(name, lines):
    signatures = []
    failures = 0
    footer = None

    for line in lines:
        line = line.strip()

        if not line:
            continue

        if footer is not None:
            return []

        if line.startswith(("coremath pow campaign ", "mpfr pow campaign ", "mpfr ccm::fma")):
            continue

        if line.startswith("path="):
            fields = dict(token.split("=", 1) for token in line.split())
            failures += int(fields["failures"])
        elif line.startswith(("HARD FAILURE coremath_bit_mismatch ", "HARD FAILURE mpfr_hard_failure ")):
            if not all(key in line for key in (" fn=", " path=", " rounding=", " actual=0x", " expected=0x", " ulp=")):
                return []

            if not ((" base=0x" in line and " exponent=0x" in line)
                    or all(key in line for key in (" x=0x", " y=0x", " z=0x"))):
                return []

            signatures.append(f"{name} {line}")
        elif line.startswith("oracle event log: "):
            footer = line
        else:
            return []

    if footer and footer.endswith(" hard_failures=yes") and len(signatures) == failures:
        return signatures

    return []


def unary_signatures(name, output, trace):
    prefix = "reference disagreements (inf/zero/overflow/ulp ceiling): "
    lines = output.strip().splitlines()

    if not lines or not lines[-1].startswith(prefix):
        return []

    known = ("mpfr ccm::", "seeded cases: ", "deduplicated: removed ", "function=ccm::", "ulp_histogram finite=")

    if any(not line.startswith(known) for line in lines[:-1]):
        return []

    count = int(lines[-1][len(prefix):])

    if not any(line.startswith("function=") and f" hard_failures={count} " in line for line in lines):
        return []

    records = trace.read_text(encoding="utf-8").splitlines()

    if len(records) != count:
        return []

    keys = ("rounding=", "inputs=0x", "actual=0x", "expected=0x")

    for record in records:
        fields = record.split()

        if len(fields) != len(keys) or not all(field.startswith(key) and field != key for field, key in zip(fields, keys)):
            return []

    return [f"{name} {record}" for record in records]


def completed_cases(report, expected, suite_status):
    cases = ET.parse(report).getroot().findall("testcase")
    names = {case.get("name") for case in cases}

    if not expected or len(cases) != len(expected) or names != set(expected):
        raise ValueError(f"CTest execution inventory differs: expected {sorted(expected)}, observed {sorted(names)}")

    double_shaped = any(
        case.get("name") == "ccmath-rigorous-mpfr-powl" and case.get("status") == "run"
        and case.findtext("system-out", "").startswith("powl MPFR harness format=double_shaped digits=53 max_exponent=1024 ")
        for case in cases
    )

    for case in cases:
        status = case.get("status")
        failure = case.find("failure")
        skipped = case.findall("skipped")

        if (double_shaped and case.get("name") == "ccmath-rigorous-mpfr-extended" and status == "notrun"
                and len(skipped) == 1 and skipped[0].get("message") == "SKIP_RETURN_CODE=77"
                and failure is None and case.find("error") is None):
            continue

        if (skipped or case.find("error") is not None
                or status not in ("run", "fail") or (status == "fail") != (failure is not None)
                or (suite_status == 0 and failure is not None)):
            raise ValueError(f"CTest campaign {case.get('name')} did not complete with the reported status: {status}")

    return cases


def ctest_failures(cases, directory, expected, trace_filename):
    signatures = []

    for case in cases:
        failure = case.find("failure")

        if failure is None:
            continue

        if failure.get("message") != "Failed":
            return []

        name = case.attrib["name"]
        assertions = directory / f"{name}.xml"
        output = case.findtext("system-out", "")

        if name.startswith("ccmath-rigorous-mpfr-unary-"):
            cwd = next(p["value"] for p in expected[name]["properties"] if p["name"] == "WORKING_DIRECTORY")
            observed = unary_signatures(name, output, Path(cwd) / trace_filename)
        elif assertions.is_file():
            observed = assertion_signatures(name, assertions)
        else:
            observed = mismatch_signatures(name, output.splitlines())

        if not observed:
            return []

        signatures.extend(observed)

    return signatures


def write_report(path, signatures):
    Path(path).write_text(json.dumps(sorted(signatures)), encoding="utf-8")


def report_failures(destination, directory, suite_status, extended_status, expected, cases, trace_filename):
    if suite_status not in (0, 8) or extended_status not in (0, 1):
        return

    signatures = []

    if suite_status:
        signatures = ctest_failures(cases, directory, expected, trace_filename)

        if not signatures:
            return

    if extended_status:
        extended = directory / "extended.json"

        if not extended.is_file():
            return

        records = json.loads(extended.read_text(encoding="utf-8"))

        if not records:
            return

        signatures.extend(records)

    if signatures:
        write_report(destination, signatures)

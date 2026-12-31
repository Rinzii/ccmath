import hashlib
import math
import os
from pathlib import Path
import subprocess
import xml.etree.ElementTree as ET


def numeric_input(value, hexadecimal=False):
    if hexadecimal and not value.lower().lstrip("+-").startswith("0x") and value not in {"inf", "-inf"}:
        return False

    try:
        return not math.isnan((float.fromhex if hexadecimal else float)(value))
    except ValueError:
        return False
    except OverflowError:
        return True


def invocation_input(statement, description):
    types = {"float", "double", "long_double"}

    if statement == "SCOPED_TRACE(UnaryComparisonTrace(input, caller_file, caller_line));":
        kind, _, value = description.partition(" input=")

        if kind.removeprefix("unary=") in types and kind.startswith("unary=") and numeric_input(value, True):
            return True
    elif '"comparison="' in statement and description in {f"comparison={kind}" for kind in types}:
        return False
    elif '"backend=' in statement:
        tag, *fields = description.split()
        keys = ["base=", "exponent="] if " base=" in statement else ["exponent="]

        if (tag in {"backend=pow", "backend=pow_gen"} and f'"{tag} ' in statement and len(fields) == len(keys)
                and all(field.startswith(key) and numeric_input(field[len(key):], True) for key, field in zip(keys, fields))):
            return True

    raise ValueError("Unrecognized comparison invocation")


def changed_lines(base, path):
    if subprocess.run(["git", "cat-file", "-e", f"{base}:{path}"], stderr=subprocess.DEVNULL).returncode:
        raise ValueError(f"{path} did not exist on main")

    patch = subprocess.check_output(
        ["git", "--literal-pathspecs", "diff", "--no-ext-diff", "--no-textconv", "--no-color",
         "--no-renames", "--text", "--unified=0", "--inter-hunk-context=0", base, "--", path],
        text=True, errors="replace",
    )
    changes = []

    for header in patch.splitlines():
        if header.startswith("@@ -"):
            _, old, new, *_ = header.split()
            old_count = int(old.partition(",")[2] or "1")
            start, _, count = new[1:].partition(",")
            changes.append((int(start), int(count or "1"), old_count))

    return changes


def assertion_signatures(name, report):
    execution = ET.parse(report).getroot()
    source = Path.cwd().as_posix() + "/"
    base = os.environ.get("CI_MAIN_BASE")
    changes = {}
    sources = {}

    def main_location(location, trace=False):
        if location.endswith(")"):
            filename, _, line = location[:-1].rpartition("(")
        else:
            filename, _, line = location.rpartition(":")

        filename = filename.replace("\\", "/")

        if not filename.startswith(source) or not line.isdigit() or int(line) < 1:
            raise ValueError(f"{name} has an unrecognized GoogleTest source location")

        path = filename[len(source):]

        if Path(path).is_absolute() or ".." in Path(path).parts:
            raise ValueError(f"{name} location outside the source tree")

        if base and path not in changes:
            changes[path] = changed_lines(base, path)

        number = int(line)

        if path not in sources:
            sources[path] = Path(path).read_text(encoding="utf-8").splitlines()

        if number > len(sources[path]):
            raise ValueError(f"{path}:{line} is outside the source file")

        statement = sources[path][number - 1].strip()
        offset = 0

        for start, count, old_count in changes.get(path, ()):
            if number < start or (count == 0 and number == start):
                break

            if number < start + count:
                if trace and not old_count and statement.startswith("SCOPED_TRACE("):
                    return f"{path}:{start + offset - 1}+{number - start + 1}:{statement}", path, number

                raise ValueError(f"{path}:{line} changed since main")

            offset += old_count - count

        return f"{path}:{number + offset}", path, number

    signatures = []
    failed_cases = 0

    for case in execution.iter("testcase"):
        assertions = case.findall("failure")

        if not assertions:
            continue

        if (case.get("status") != "run" or case.get("result") != "completed"
                or not case.get("classname") or not case.get("name")):
            raise ValueError(f"{name} failed outside a completed GoogleTest case")

        definition, case_file, case_line = main_location(f"{case.get('file', '')}:{case.get('line', '')}")
        lines = sources[case_file]
        case_end = next((number for number in range(case_line, len(lines)) if lines[number] == "}"), case_line)
        failed_cases += 1

        for assertion in assertions:
            location, _, message = assertion.get("message", "").partition("\n")
            details, separator, trace = message.partition("\nGoogle Test trace:\n")

            if not details.strip() or not separator or not trace.strip():
                raise ValueError(f"{name} has no GoogleTest input trace for its assertion")

            site, site_path, site_line = main_location(location)
            identity = [definition, site, details]
            input_traced = False
            invocation_traced = site_path == case_file and case_line < site_line <= case_end

            for frame in trace.rstrip("\n").splitlines():
                location, separator, value = frame.partition(": ")

                if not separator or not value.strip():
                    raise ValueError(f"{name} has an incomplete GoogleTest trace")

                origin, path, number = main_location(location, trace=True)
                statement = sources[path][number - 1].strip()

                if statement.startswith("SCOPED_TRACE(") and " caller=" in value:
                    description, _, caller = value.partition(" caller=")
                    call_site, caller_path, caller_line = main_location(caller)
                    has_input = invocation_input(statement, description)

                    if caller_path == case_file and case_line < caller_line <= case_end:
                        invocation_traced = True
                        input_traced |= has_input

                    value = f"{description} caller={call_site}"
                elif path == case_file and case_line < number <= case_end and statement.startswith("SCOPED_TRACE("):
                    expression = statement[len("SCOPED_TRACE("):-2]
                    input_traced |= all(member.isidentifier() for member in expression.split(".")) and numeric_input(value)

                identity.append(f"{origin}: {value}")

            if not input_traced or not invocation_traced:
                raise ValueError(f"{name} has no comparable input and assertion invocation in its GoogleTest trace")

            digest = hashlib.sha256("\n".join(identity).encode()).hexdigest()
            signatures.append(f"{name} {case.attrib['classname']}.{case.attrib['name']} {site} {digest}")

    if (execution.tag != "testsuites" or not failed_cases or execution.get("failures") != str(failed_cases)
            or execution.get("errors") != "0" or execution.find(".//error") is not None):
        raise ValueError(f"{name} GoogleTest failure counts do not match its assertions")

    return signatures

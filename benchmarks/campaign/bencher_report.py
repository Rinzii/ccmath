import json
import math
from collections import defaultdict
from datetime import datetime
from pathlib import Path

from bencher import COMPILE_REPETITIONS, GCEM_PROVIDERS, RUNTIME_REPETITIONS, selected_cases
from bencher_evidence import CONSOLE, check_accuracy_cases, check_runtime_cases, validate_report
from compile_bench import workloads
from function_labels import function_label
from registry import ccmath_path_operation, load_families
from report_timing import BASELINE, BUILTIN, CCMATH, CONTROL, GCC_BUILTIN, GENERIC, RUNTIME_CONTROLS, library_name


MEASUREMENTS = {
    "runtime": "Runtime",
    "constant-init": "Compile-time initialization",
}


def read_evidence(directory):
    captures = sorted(directory.glob("report-*.json"))
    if (directory / "native.json").exists():
        if captures:
            raise ValueError("Keep native AArch64 and Bencher evidence in separate directories")

        return native_captures(directory)

    if not captures:
        raise ValueError(f"No Bencher reports in {directory}")

    captures = [json.loads(path.read_text()) for path in captures]
    seen = set()
    for capture in captures:
        report = capture["report"]
        validate_report(report, capture["job"], report["uuid"], capture["commit"], capture["branch"],
                        capture["testbed"], "cpp_google" if capture["kind"] == "runtime" else "json")
        if capture["kind"] == "runtime" and "expectedCases" in capture:
            check_runtime_cases(report, capture["expectedCases"])
        if capture["kind"] == "accuracy":
            check_accuracy_cases(report, capture["accuracy"])
        if report["uuid"] in seen:
            raise ValueError(f"Duplicate Bencher report {report['uuid']}")

        seen.add(report["uuid"])

    if len({(capture["project"], capture["commit"], capture["branch"]) for capture in captures}) != 1:
        raise ValueError("Evidence combines distinct Bencher projects, commits or branches")

    return captures


def native_runtime(path, batch, manifest):
    raw = json.loads(path.read_bytes())
    if raw["context"]["compiler"].lower() != manifest["compiler"]:
        raise ValueError("Native runtime compiler does not match the manifest")

    measured = defaultdict(dict)
    for row in raw["benchmarks"]:
        name = row["run_name"]
        statistic = row["aggregate_name"]
        if statistic == "cv":
            continue

        if row["time_unit"] != "ns" or row["repetitions"] != manifest["runtimeRepetitions"]:
            raise ValueError(f"Unexpected native benchmark units or repetition count for {name}")

        key = "std_dev" if statistic == "stddev" else statistic
        if key in measured[name]:
            raise ValueError(f"Duplicate {statistic} for {name}")

        measured[name][key] = row["real_time"]

    if sorted(measured) != sorted(batch["cases"]) or not measured:
        raise ValueError(f"Native measurements differ from the registered runtime batch in {path}")

    return [(name, {}, metrics) for name, metrics in measured.items()]


def native_captures(directory):
    manifest = json.loads((directory / "native.json").read_bytes())
    if manifest["architecture"] != "aarch64" or manifest["platform"] != "Linux":
        raise ValueError("Expected native Linux AArch64 evidence")

    metadata = {key: manifest[key] for key in ("compiler", "commit", "branch", "cpus", "collected", "runUrl", "platform")}
    metadata["source"] = "Native Linux AArch64"

    def evidence_file(name):
        if Path(name).name != name or (directory / name).resolve().parent != directory.resolve():
            raise ValueError(f"Invalid native evidence filename {name}")

        return directory / name

    captures = []
    for batch in manifest["runtime"]:
        if batch["scope"] not in {"peers", "gcem"}:
            raise ValueError("Unknown native runtime provider scope")

        timings = native_runtime(evidence_file(batch["file"]), batch, manifest)
        captures.append(dict(metadata, kind="runtime", scope=batch["scope"], timings=timings,
                             repetitions=manifest["runtimeRepetitions"]))

    for filename in manifest["compile"]:
        probes = json.loads(evidence_file(filename).read_bytes())
        timings = [(name, sample["parameters"], sample["measures"]["latency"])
                   for name, samples in probes.items() for sample in samples]
        compilers = {parameters["compiler"] for _, parameters, _ in timings}
        if len(compilers) != 1:
            raise ValueError("Expected one compiler for a native compile batch")

        captures.append(dict(metadata, kind="compile", compiler=compilers.pop(), timings=timings,
                             repetitions=manifest["compileRepetitions"]))

    for filename in manifest["accuracy"]:
        accuracy = json.loads(evidence_file(filename).read_bytes())
        captures.append(dict(metadata, kind="accuracy", accuracy=accuracy))

    if not captures:
        raise ValueError("No native measurements in this selection")

    return captures


def source_name(capture):
    return capture.get("source", "Bencher Intel v1")


def report_url(capture):
    if "report" in capture:
        return f"{CONSOLE}{capture['project']}/reports/{capture['report']['uuid']}"

    return None


def measurements(capture):
    if "timings" in capture:
        yield from capture["timings"]
        return

    for iteration in capture["report"]["results"]:
        for result in iteration:
            name = result["benchmark"]["name"]
            latency = next((entry for entry in result["measures"] if entry["measure"]["slug"] == "latency"), None)
            if latency is None:
                raise ValueError(f"No latency measure for {name}")

            metrics = {metric["name"]: metric["value"] for metric in latency["metrics"]}
            yield name, result["variant"]["parameters"], metrics


def numeric_metrics(name, metrics, statistic, divisor):
    elapsed = metrics.get(statistic)
    spread = metrics.get("std_dev")
    if elapsed is None or not math.isfinite(elapsed) or elapsed <= 0:
        raise ValueError(f"Invalid {statistic} for {name}")

    if spread is None or not math.isfinite(spread) or spread < 0:
        raise ValueError(f"Invalid repetition spread for {name}")

    return {"latency": elapsed / divisor, "latencyStdDev": spread / divisor}


def compile_registry():
    rows = {}
    for row in workloads(None, direct=True):
        for hard in (False, True):
            if hard and not row["hard_profile"]:
                continue

            workload = row["name"] + ("_hard" if hard else "")
            rows[workload] = {
                "symbol": row["symbol"], "input_types": row["inputs"], "output_types": row["outputs"],
                "precision": row["precision"], "workload": row["name"] + ("_hard" if hard else "_ordinary"),
            }

    return rows


def isolated_batch(capture):
    return capture.get("scope") == "gcem" or capture.get("testbed", "").endswith("-gcem")


def check_timings(captures, registration):
    expected = {(row["precision"], f"{row['name']}_{profile}")
                for family in load_families().values() for row in family if ccmath_path_operation(row)
                for profile in ("ordinary", "hard") if profile == "ordinary" or row["hard_profile"]}
    generic = {(row["precision"], row["workload"]) for row in registration.values() if row["variant"] == "ccmath_generic"}
    if generic != expected:
        raise ValueError("Incomplete generic runtime registration")

    for scope in ("peers", "gcem"):
        batches = [item for item in captures["runtime"] if isolated_batch(item) == (scope == "gcem")]
        names = [name for batch in batches for name, _, _ in measurements(batch)]
        if not names or sorted(names) != sorted(selected_cases(registration, scope)):
            raise ValueError(f"Incomplete {scope} runtime measurements")

        if any(batch["repetitions"] != RUNTIME_REPETITIONS for batch in batches):
            raise ValueError("Incorrect runtime repetition count")

    if any(batch["repetitions"] != COMPILE_REPETITIONS for batch in captures["compile"]):
        raise ValueError("Incorrect compile repetition count")

    probes = compile_registry()
    compiled = compile_rows(captures["compile"], probes, "mean")
    for row in probes.values():
        implementations = compiled[row["precision"], row["workload"]]
        if GENERIC not in implementations or CONTROL not in implementations:
            raise ValueError(f"Incomplete constant initialization for {row['workload']}")

        supported = implementations[GENERIC]["gccBuiltinSupported"]
        if supported not in ("yes", "no") or (supported == "yes") != (GCC_BUILTIN in implementations):
            raise ValueError(f"Inconsistent GCC builtin measurements for {row['workload']}")


def runtime_rows(captures, registration, statistic):
    batches = defaultdict(lambda: defaultdict(dict))
    for capture in captures:
        isolated = isolated_batch(capture)
        url = report_url(capture)
        for name, parameters, metrics in measurements(capture):
            if not name.startswith("standard/"):
                continue

            row = registration[name]
            if parameters:
                raise ValueError(f"Unexpected runtime parameters for {name}")

            key = (row["precision"], row["workload"])
            library = library_name(row["variant"])
            if library in {BASELINE, BUILTIN}:
                continue

            if isolated and library != GENERIC and row["variant"] not in GCEM_PROVIDERS:
                raise ValueError(f"Unexpected isolated implementation {name}")

            variants = batches[isolated][key]
            if library in variants:
                raise ValueError(f"Duplicate runtime measurement: {key} {library}")

            variants[library] = {"library": library, "reportUrl": url, **numeric_metrics(name, metrics, statistic, 1)}

    for key, isolated in batches[True].items():
        main = batches[False][key]
        if not main:
            main.update(isolated)
            continue

        paired = isolated.get(GENERIC)
        for library, variant in isolated.items():
            if library == GENERIC:
                continue

            if library in main:
                raise ValueError(f"Duplicate isolated runtime measurement: {key} {library}")

            if paired:
                variant.update(matchedBaseline=paired["latency"], matchedBaselineStdDev=paired["latencyStdDev"],
                               matchedBaselineReportUrl=paired["reportUrl"])
            else:
                variant["separateBatch"] = True

            main[library] = variant

    return batches[False]


def compile_rows(captures, registry, statistic):
    groups = defaultdict(dict)
    for capture in captures:
        url = report_url(capture)
        for name, params, metrics in measurements(capture):
            family, mode_name, workload = name.split("/")
            if family != "compile":
                raise ValueError(f"Unrecognized compile benchmark {name}")

            if mode_name != "constant-init":
                continue

            row = registry[workload]
            key = (row["precision"], row["workload"])
            if params["compiler"] != capture["compiler"] or params["inputs"] != 64:
                raise ValueError(f"Unexpected compiler probe parameters for {name}")

            library = library_name(params["implementation"])
            library = CONTROL if library == "control" else library
            if library in {BASELINE, BUILTIN}:
                continue

            variants = groups[key]
            if library in variants:
                raise ValueError(f"Duplicate compile measurement: {key} {library}")

            variants[library] = {"library": library, "reportUrl": url, **numeric_metrics(name, metrics, statistic, 1_000_000)}
            if library == GENERIC:
                variants[library]["gccBuiltinSupported"] = params.get("gcc_builtin_supported")

    return groups


def dataset(captures, rows, metadata, mode, statistic):
    runtime = mode == "runtime"
    functions = defaultdict(list)
    for key, variants in sorted(rows.items(), key=lambda item: (item[0][0], item[0][1].rsplit("_", 1)[0],
                                                               item[0][1].endswith("_hard"))):
        excluded = CCMATH | RUNTIME_CONTROLS if runtime else CCMATH
        if GENERIC not in variants or all(library in excluded for library in variants):
            continue

        row = metadata[key]
        precision, workload = key
        label = function_label(row["symbol"], workload, row["input_types"], row["output_types"])
        difficulty = "Hard inputs" if workload.endswith("_hard") else "Common inputs"
        functions[row["symbol"]].append({
            "precision": precision, "workload": workload, "difficulty": difficulty,
            "label": label.replace(" returns ", " \u2192 "), "referenceLibrary": GENERIC,
            "variants": list(variants.values()),
        })

    if not functions:
        return None

    compilers = {capture["compiler"] for capture in captures}
    repetitions = {capture["repetitions"] for capture in captures}
    if len(compilers) != 1 or len(repetitions) != 1:
        raise ValueError("A report section must use one compiler and repetition count")

    first = captures[0]
    if "collected" in first:
        collected = min(capture["collected"] for capture in captures)
    else:
        start = min(datetime.fromisoformat(capture["report"]["start_time"]) for capture in captures)
        collected = start.strftime("%Y-%m-%d %H:%M UTC")

    return {
        "commit": first["commit"], "testbed": source_name(first), "runUrl": first["runUrl"],
        "cpus": list(dict.fromkeys(" | ".join(capture["cpus"]) for capture in captures)),
        "compiler": first["compiler"], "collected": collected,
        "measurement": MEASUREMENTS[mode], "unit": "ns" if runtime else "ms", "statistic": statistic,
        "repetitions": first["repetitions"], "explicitPaths": True,
        "functions": [{"name": name, "groups": groups} for name, groups in sorted(functions.items())],
    }

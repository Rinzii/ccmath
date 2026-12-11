import json
import math
from collections import defaultdict
from datetime import datetime

from bencher import GCEM_PROVIDERS
from bencher_evidence import CONSOLE, check_accuracy_cases, check_runtime_cases, validate_report
from compile_bench import workloads
from function_labels import function_label
from report_timing import BASELINE, CCMATH, CONTROL, library_name


BUILTIN = "CCMath compiler builtin"
GENERIC = "CCMath generic"
REFERENCES = (BUILTIN, GENERIC)
MEASUREMENTS = {
    "runtime": "Runtime",
    "runtime-compile": "Runtime compile time",
    "constant-init": "Compile-time initialization",
}


def read_evidence(directory):
    captures = sorted(directory.glob("report-*.json"))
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


def numeric_metrics(result, statistic, divisor):
    latency = next((measure for measure in result["measures"] if measure["measure"]["slug"] == "latency"), None)
    if latency is None:
        raise ValueError(f"No latency measure for {result['benchmark']['name']}")

    metrics = {metric["name"]: metric["value"] / divisor for metric in latency["metrics"]}
    elapsed = metrics.get(statistic)
    spread = metrics.get("std_dev")
    if elapsed is None or not math.isfinite(elapsed) or elapsed <= 0:
        raise ValueError(f"Invalid {statistic} for {result['benchmark']['name']}")
    if spread is None or not math.isfinite(spread) or spread < 0:
        raise ValueError(f"Invalid repetition spread for {result['benchmark']['name']}")

    return {"latency": elapsed, "latencyStdDev": spread}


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


def runtime_rows(captures, registration, statistic):
    batches = defaultdict(lambda: defaultdict(dict))
    for capture in captures:
        report = capture["report"]
        isolated = capture["testbed"].endswith("-gcem")
        url = f"{CONSOLE}{capture['project']}/reports/{report['uuid']}"
        for iteration in report["results"]:
            for result in iteration:
                name = result["benchmark"]["name"]
                if not name.startswith("standard/"):
                    continue

                row = registration[name]
                if result["variant"]["parameters"]:
                    raise ValueError(f"Unexpected runtime parameters for {name}")

                key = (row["precision"], row["workload"])
                library = library_name(row["variant"])
                if library == BASELINE:
                    continue

                if isolated and library not in REFERENCES and row["variant"] not in GCEM_PROVIDERS:
                    raise ValueError(f"Unexpected isolated implementation {name}")

                variants = batches[isolated][key]
                if library in variants:
                    raise ValueError(f"Duplicate runtime measurement: {key} {library}")

                variants[library] = {
                    "library": library, "reportUrl": url, **numeric_metrics(result, statistic, 1),
                }

    for key, isolated in batches[True].items():
        main = batches[False][key]
        if not main:
            main.update(isolated)
            continue

        reference = next((name for name in REFERENCES if name in main), None)
        paired = isolated.get(reference)
        for library, variant in isolated.items():
            if library in REFERENCES:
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


def compile_rows(captures, registry, mode, statistic):
    groups = defaultdict(dict)
    for capture in captures:
        report = capture["report"]
        url = f"{CONSOLE}{capture['project']}/reports/{report['uuid']}"
        for iteration in report["results"]:
            for result in iteration:
                name = result["benchmark"]["name"]
                family, mode_name, workload = name.split("/")
                if family != "compile":
                    raise ValueError(f"Unrecognized compile benchmark {name}")
                if ("runtime-compile" if mode_name == "runtime" else mode_name) != mode:
                    continue

                row = registry[workload]
                key = (row["precision"], row["workload"])
                params = result["variant"]["parameters"]
                if params["compiler"] != capture["compiler"] or params["inputs"] != 64:
                    raise ValueError(f"Unexpected compiler probe parameters for {name}")

                library = library_name(params["implementation"])
                library = CONTROL if library == "control" else library
                if library == BASELINE:
                    continue

                variants = groups[key]
                if library in variants:
                    raise ValueError(f"Duplicate compile measurement: {key} {library}")

                variants[library] = {"library": library, "reportUrl": url, **numeric_metrics(result, statistic, 1_000_000)}

    return groups


def dataset(captures, rows, metadata, mode, statistic):
    runtime = mode == "runtime"
    functions = defaultdict(list)
    for key, variants in sorted(rows.items(), key=lambda item: (item[0][1].endswith("_hard"), item[0])):
        reference = next((library for library in REFERENCES if library in variants), None)
        excluded = CCMATH | {CONTROL} if runtime else CCMATH
        if reference is None or all(library in excluded for library in variants):
            continue

        row = metadata[key]
        precision, workload = key
        label = function_label(row["symbol"], workload, row["input_types"], row["output_types"])
        difficulty = ("Runtime compile" if mode == "runtime-compile"
                      else "Hard inputs" if workload.endswith("_hard") else "Common inputs")
        functions[row["symbol"]].append({
            "precision": precision, "workload": workload, "difficulty": difficulty,
            "label": label.replace(" returns ", " \u2192 "), "referenceLibrary": reference,
            "variants": list(variants.values()),
        })

    if not functions:
        return None

    compilers = {capture["compiler"] for capture in captures}
    repetitions = {capture["repetitions"] for capture in captures}
    if len(compilers) != 1 or len(repetitions) != 1:
        raise ValueError("A report section must use one compiler and repetition count")

    first = captures[0]
    collected = min(datetime.fromisoformat(capture["report"]["start_time"]) for capture in captures)
    return {
        "commit": first["commit"], "testbed": "Bencher Intel v1", "runUrl": first["runUrl"],
        "cpus": list(dict.fromkeys(" | ".join(capture["cpus"]) for capture in captures)),
        "compiler": first["compiler"], "collected": collected.strftime("%Y-%m-%d %H:%M UTC"),
        "measurement": MEASUREMENTS[mode], "unit": "ns" if runtime else "ms", "statistic": statistic,
        "repetitions": first["repetitions"], "explicitPaths": True,
        "functions": [{"name": name, "groups": groups} for name, groups in sorted(functions.items())],
    }

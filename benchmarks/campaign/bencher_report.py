import json
import math
from collections import defaultdict
from datetime import datetime

from bencher import GCEM_PROVIDERS, HARD_POW_PROFILES
from bencher_evidence import CONSOLE, check_accuracy_cases, check_runtime_cases, validate_report
from compile_bench import workloads
from function_labels import function_label
from report_timing import BASELINE, CCMATH, CONTROL, RUNTIME_CONTROLS, library_name


BUILTIN = "CCMath compiler builtin"
GENERIC = "CCMath generic"
REFERENCES = (BUILTIN, GENERIC)
MEASUREMENTS = {
    "runtime": "Runtime",
    "runtime-compile": "Runtime compile time",
    "constant-init": "Compile-time initialization",
}
POW_PROFILES = {
    "ordinary": "Noninteger exponents", "integer_exponents": "Integer-valued exponents",
    "large_exponents": "Large exponents", "wide_range": "Wide range",
    "fixed_3": "Fixed exponent 3", "fixed_7": "Fixed exponent 7",
}
LEGACY_BACKENDS = {"gen": GENERIC, "amd_libm": "AMD LibM", "openlibm": "OpenLibm"}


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


def runtime_rows(captures, registration, statistic, *, suite="standard"):
    batches = defaultdict(lambda: defaultdict(dict))
    for capture in captures:
        report = capture["report"]
        isolated = capture["testbed"].endswith("-gcem")
        url = f"{CONSOLE}{capture['project']}/reports/{report['uuid']}"
        for iteration in report["results"]:
            for result in iteration:
                name = result["benchmark"]["name"]
                if not name.startswith(suite + "/"):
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


def pow_study_registry(captures):
    registry = {}
    for capture in captures:
        for iteration in capture["report"]["results"]:
            for result in iteration:
                name = result["benchmark"]["name"]
                if not name.startswith("pow/"):
                    continue

                _, precision, profile, variant, clock = name.split("/")
                if clock != "real_time":
                    raise ValueError(f"Unexpected clock for {name}")

                types = [precision, precision]
                label = function_label("ccm::pow", "", types, [precision])
                sample = "hard" if profile in HARD_POW_PROFILES else "ordinary"
                registry[name] = {
                    "precision": precision, "workload": f"pow_study_{profile}_{sample}", "variant": variant,
                    "symbol": "ccm::pow", "input_types": types, "output_types": [precision],
                    "label": f"{label} | {POW_PROFILES[profile]}",
                }

    return registry


def legacy_case(result):
    name = result["benchmark"]["name"].removeprefix("BM_power_").removesuffix("/real_time")
    operation, _, suffix = name.partition("_")
    if operation not in {"sqrt", "pow"}:
        return None

    backend = next((part for part in LEGACY_BACKENDS if suffix.startswith(part + "_")), None)
    if backend is None:
        return None

    profile = suffix.removeprefix(backend + "_")
    size = result["variant"]["parameters"].get("@arg0")
    inputs = ["f64"] * (2 if operation == "pow" else 1)
    if operation == "pow":
        count = 1024
        detail = profile.replace("_", " ").capitalize()
    elif profile in {"rand_int", "rand_double"}:
        if type(size) is not int or size <= 0:
            raise ValueError(f"Missing legacy batch size for {name}")

        count = size
        detail = f"{size:,} random {'integers' if profile == 'rand_int' else 'doubles'}"
    else:
        count = 1
        detail = f"x = {size if profile == 'scalar' else 4}"

    symbol = "ccm::" + operation
    label = function_label(symbol, "", inputs, ["f64"])
    sample = "hard" if operation == "pow" and profile in {"compound_long", "wide_base"} else "ordinary"
    return {
        "precision": "f64", "workload": f"{operation}_{profile}_{size}_{sample}",
        "symbol": symbol, "input_types": inputs, "output_types": ["f64"],
        "label": f"{label} | {detail}",
    }, LEGACY_BACKENDS[backend], count


def legacy_runtime_rows(captures):
    groups = defaultdict(dict)
    registry = {}
    for capture in captures:
        report = capture["report"]
        url = f"{CONSOLE}{capture['project']}/reports/{report['uuid']}"
        for iteration in report["results"]:
            for result in iteration:
                name = result["benchmark"]["name"]
                if not name.startswith(("BM_power_pow_", "BM_power_sqrt_")):
                    continue

                legacy = legacy_case(result)
                if legacy is None:
                    continue

                row, library, count = legacy
                key = row["precision"], row["workload"]
                if library in groups[key]:
                    raise ValueError(f"Duplicate runtime measurement: {key} {library}")

                registry[key] = row
                groups[key][library] = {"library": library, "reportUrl": url, **numeric_metrics(result, "mean", count)}

    return groups, registry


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
        excluded = CCMATH | RUNTIME_CONTROLS if runtime else CCMATH
        if reference is None or all(library in excluded for library in variants):
            continue

        row = metadata[key]
        precision, workload = key
        label = row["label"] if "label" in row else function_label(row["symbol"], workload, row["input_types"], row["output_types"])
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

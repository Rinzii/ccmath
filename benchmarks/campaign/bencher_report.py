import json
import math
from collections import defaultdict
from datetime import datetime
from pathlib import Path
from tempfile import TemporaryDirectory

import report_accuracy
import report_profiles
import report_timing
from bencher import COMPILE_REPETITIONS, GCEM_PROVIDERS, RUNTIME_REPETITIONS, selected_cases
from bencher_evidence import CONSOLE, check_accuracy_cases, check_runtime_cases, validate_report
from compile_bench import workloads
from function_labels import function_label
from registry import ccmath_path_operation, load_families
from report_files import REPORT_FOLDERS, replace_report, workflow_identity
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


def add_timing(summaries, details, index, work, source):
    overview, functions, entries = report_timing.render(source, work, cutoff=10)
    index[source["measurement"]] = entries
    summaries.extend(overview)
    details.extend([f"## {source['measurement']} by function", *functions])


def runtime_section(registration, captures):
    rows = runtime_rows(captures, registration, "mean")
    metadata = {(row["precision"], row["workload"]): row for row in registration.values()}

    return dataset(captures, rows, metadata, "runtime", "mean")


def function_index(index):
    rows = ["| Function | " + " | ".join(index) + " |", "|" + " --- |" * (len(index) + 1)]
    functions = sorted(set().union(*index.values()))

    for name in functions:
        links = [entries.get(name, "-") for entries in index.values()]
        rows.append(f"| {name} | " + " | ".join(links) + " |")

    return "\n".join(rows)


def markdown(reports, summaries, methods, details, index):
    first = reports[0]
    source = source_name(first)
    runtime = next((report for report in reports if report["kind"] != "compile"), None)

    if runtime:
        source += f" | LLVM Clang {runtime['compiler'].split()[1]} (runtime)"

    initialization = next((report for report in reports if report["kind"] == "compile"), None)

    if initialization:
        source += f" | GCC {initialization['compiler'].split()[1]} (initialization)"

    source += f" | {first['commit'][:12]}"
    runs = list(dict.fromkeys(report["runUrl"] for report in reports))

    for run_number, url in enumerate(runs, 1):
        label = "GitHub Actions run" if len(runs) == 1 else f"GitHub Actions run {run_number}"
        source += f" | [{label}]({url})"

    lines = ["# CCMath benchmarks", source]

    if not summaries and not details:
        lines.append("No chartable comparisons in this selection.")

        return "\n\n".join(lines) + "\n"

    lines.append(report_timing.GENERIC_NOTE)
    links = ["[Methodology](#methodology)"]

    if "Runtime" in methods:
        links.append("[Runtime](#runtime)")

    if "Paired workloads" in methods:
        links.extend(["[Input mixes](#input-mixes)", "[Detailed workloads](#detailed-workloads)"])

    if "Constant initialization" in methods:
        links.append("[Compile-time initialization](#compile-time-initialization)")
    else:
        lines.append("No constant initialization timings for this selection.")

    if "Accuracy" in methods:
        links.append("[MPFR accuracy](#mpfr-accuracy)")

    lines.extend(["## Index", " | ".join(links), function_index(index), "## Methodology"])

    for heading, notes in methods.items():
        lines.extend([f"**{heading}**", "\n".join(notes)])

    lines.extend(summaries)
    lines.extend(details)

    return "\n\n".join(lines) + "\n"


def render_sections(captures, registration, batch_size, paired, work):
    summaries = []
    details = []
    index = {}
    methods = {}

    runtime = runtime_section(registration, captures["runtime"])

    if runtime or captures["accuracy"]:
        commit = (captures["runtime"] or captures["accuracy"])[0]["commit"]
        methods["Inputs"] = [
            "For each overload, we give every library the same inputs.",
            "Common inputs sample each range uniformly. Hard inputs stress cases such as large angles for sin and subnormal inputs for sqrt.",
            "\n<details><summary>Input seeds</summary>\n",
            "To reproduce a set of inputs, look up the seed for that overload and workload in corpus.json.",
            f"You can also see [how we generate the inputs](https://github.com/Rinzii/ccmath/blob/{commit}/benchmarks/src/standard/prepare_corpus.py).\n\n</details>",
        ]

    if runtime:
        if batch_size is not None:
            runtime["batchSize"] = batch_size

        add_timing(summaries, details, index, work, runtime)
        methods["Runtime"] = [
            "We load the inputs before timing each function. After warmup, we time the functions in random order.",
            "The bars show mean wall time and the whiskers extend one sample standard deviation on either side of the mean.",
            "We calculate each ratio using CCMath generic from the same batch.",
        ]

        if "batchSize" in runtime:
            methods["Runtime"].extend([
                "The overview shows nanoseconds per batch. For individual functions, we show nanoseconds per call.",
                "We time GCEM in a separate batch.",
            ])

    if paired:
        notes, entries, sections = report_profiles.render(paired, work)
        methods["Paired workloads"] = notes
        index.update(entries)
        details.extend(sections)

    if captures["compile"]:
        registered = compile_registry()
        metadata = {(row["precision"], row["workload"]): row for row in registered.values()}
        rows = compile_rows(captures["compile"], registered, "mean")
        initialization = dataset(captures["compile"], rows, metadata, "constant-init", "mean")

        if initialization:
            add_timing(summaries, details, index, work, initialization)

            commit = captures["compile"][0]["commit"]
            methods["Constant initialization"] = [
                "We include a library in a [compile-time comparison]"
                f"(https://github.com/Rinzii/ccmath/blob/{commit}/benchmarks/campaign/compile_bench.py) "
                "only if every input in that case compiles as a constant expression.",
                "We use the same compiler flags for all builds, including the control that omits the math calls.",
                "We space the common inputs evenly. For hard inputs, we use fixed patterns or seed Python's Random with the overload and index.",
                "After warmup, we reverse the build order each round.",
            ]

    accuracy = captures["accuracy"]

    if accuracy:
        first = accuracy[0]
        reference = first["accuracy"]["reference"]

        if any(item["accuracy"]["reference"] != reference for item in accuracy):
            raise ValueError("Inconsistent MPFR evidence")

        source = f"{source_name(first)} | {first['compiler']} | {' | '.join(first['cpus'])}"
        report = {"source": source, "reference": reference,
                  "cases": [case for item in accuracy for case in item["accuracy"]["cases"]]}
        heatmaps, entries = report_accuracy.render(report, work)

        if heatmaps:
            index["MPFR accuracy"] = entries
            details.extend(heatmaps)
            methods["Accuracy"] = [
                "We increase MPFR precision until the lower and upper bounds round to the same value in the result type. We round to nearest with ties to even.",
                "For finite results, we report the 99th percentile and maximum error in ULP. We count disagreements on nonfinite results separately.",
            ]

    return summaries, methods, details, index


def registration_cases(registry):
    size = registry.get("batch_size")

    if type(size) is not int or size <= 0:
        raise ValueError("Runtime batch_size must be a positive integer")

    cases = {row["name"]: row for row in registry["cases"]}

    if len(cases) != len(registry["cases"]):
        raise ValueError("Duplicate runtime registration")

    return cases, size


def check_accuracy(captures, registration, batch_size):
    providers = defaultdict(set)

    for row in registration.values():
        if row["variant"] in report_accuracy.EXCLUDED or not report_accuracy.eligible(row, None):
            continue

        for channel in row["channels"]:
            providers[row["symbol"], row["workload"], row["precision"], channel].add(row["variant"])

    expected = {key: sorted(names) for key, names in providers.items() if report_accuracy.GENERIC in names}

    if not expected:
        raise ValueError("Incomplete MPFR workload coverage")

    for capture in captures:
        accuracy = capture["accuracy"]

        if accuracy["reference"]["id"] != "mpfr":
            raise ValueError("Expected MPFR accuracy measurements")

        for case in accuracy["cases"]:
            key = case["function"], case["workload"], case["precision"], case["channel"]
            names = expected.pop(key, None)

            if names is None:
                raise ValueError(f"Unexpected or duplicate MPFR workload {key}")

            if (case["count"] != batch_size or case["sample_class"] != case["workload"].rsplit("_", 1)[-1]
                    or sorted(provider["id"] for provider in case["providers"]) != names
                    or sorted((pair["left"], pair["right"]) for pair in case["pairs"]) != [("mpfr", name) for name in names]):
                raise ValueError(f"Incomplete MPFR comparison for {key}")

    if expected:
        raise ValueError("Incomplete MPFR workload coverage")


def read_campaign(directory, identity):
    reports = read_evidence(directory)

    if not (directory / "profiles").is_dir():
        raise ValueError("Missing paired workloads")

    paired = report_profiles.load(directory)
    report_profiles.check_complete(paired)

    if (paired["commit"], paired["branch"], paired["runUrl"]) != identity:
        raise ValueError("Measurements must come from the current workflow attempt and revision")

    captures = defaultdict(list)

    for item in reports:
        report_profiles.check_campaign(paired, item)
        captures[item["kind"]].append(item)

    if set(captures) != {"runtime", "compile", "accuracy"}:
        raise ValueError("A full report requires runtime, constant initialization and accuracy measurements")

    registry = json.loads((directory / "registration.json").read_bytes())
    registration, batch_size = registration_cases(registry)
    check_timings(captures, registration)
    check_accuracy(captures["accuracy"], registration, batch_size)

    return captures, registration, batch_size, paired


def check_index(index, functions):
    for section in ("Runtime", "Input mixes", "Individual workloads", "Compile-time initialization", "MPFR accuracy"):
        expected = functions & report_accuracy.MPFR_OPERATIONS if section == "MPFR accuracy" else functions

        if index.get(section, {}).keys() != expected:
            raise ValueError(f"Incomplete {section} chart index")


def generate(directories, output):
    if len(directories) != 2:
        raise ValueError("A full report requires both x64 and ARM64 evidence")

    identity = workflow_identity()
    campaigns = {}

    for directory in directories:
        captures, registration, batch_size, paired = read_campaign(directory, identity)
        campaigns[paired["architecture"]] = captures, registration, batch_size, paired

    if campaigns.keys() != REPORT_FOLDERS.keys():
        raise ValueError("A full report requires both x64 and ARM64 evidence")

    with TemporaryDirectory(dir=output.parent, ignore_cleanup_errors=True) as directory:
        staged = Path(directory) / "report"
        staged.mkdir()
        links = {}

        for architecture, folder in REPORT_FOLDERS.items():
            captures, registration, batch_size, paired = campaigns[architecture]
            work = staged / folder
            work.mkdir()
            reports = [item for batch in captures.values() for item in batch]
            summaries, methods, details, index = render_sections(captures, registration, batch_size, paired, work)
            check_index(index, paired["measurements"].keys())
            document = markdown(reports, summaries, methods, details, index)
            (work / "README.md").write_text(document, encoding="utf-8")
            links[architecture] = {name: f"[{name} workloads]({folder}/README.md#detailed-{name}-workloads)"
                                   for name in paired["measurements"]}

        commit, branch, url = identity
        overview = ["# CCMath benchmarks", f"{branch} | {commit[:12]} | [GitHub Actions run]({url})",
                    "You can read the full [x64](clang-intel-v1/README.md) and [ARM64](clang-arm64/README.md) reports or compare individual functions below.",
                    "## Index", function_index(links)]
        (staged / "README.md").write_text("\n\n".join(overview) + "\n", encoding="utf-8")
        replace_report(staged, output)

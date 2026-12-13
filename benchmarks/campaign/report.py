import argparse
import json
import os
from collections import defaultdict
from pathlib import Path
from tempfile import TemporaryDirectory

import report_accuracy
import report_profiles
import report_timing
from bencher_report import check_timings, compile_registry, compile_rows, dataset, read_evidence, runtime_rows, source_name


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
        methods["Inputs"] = [
            f"For each overload, we give every library the same {batch_size or 4096:,} inputs per set.",
            "Common inputs sample each range uniformly. Hard inputs stress cases like large angles for sin and subnormals for sqrt.",
            "\n<details><summary>Input seeds</summary>\n",
            "We seed Python Random with the first 8 bytes of the overload name's SHA-256 hash (little-endian). For hard cases we append _hard first.",
            "The common sets for abs, fdim, fma, sqrt and trunc use seeds 2026120500 through 2026120504 in that order.\n\n</details>",
        ]

    if runtime:
        if batch_size is not None:
            runtime["batchSize"] = batch_size

        add_timing(summaries, details, index, work, runtime)
        methods["Runtime"] = [
            "We load the inputs up front. Google Benchmark targets a 10 ms warmup and nine 50 ms runs in random order.",
            "Bars show mean wall time. Whiskers show one sample standard deviation.",
            "Ratios use CCMath generic from the same batch.",
        ]

        if "batchSize" in runtime:
            methods["Runtime"].extend([
                "The overview shows nanoseconds per batch and the function charts show nanoseconds per call.",
                "We run GCEM in a separate batch.",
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
            supported = sum(report_timing.GCC_BUILTIN in variants for variants in rows.values())
            methods["Constant initialization"] = [
                f"GCC builtins support {supported} of {len(rows)} cases. Each case requires all 64 inputs to compile as constant expressions.",
                "We use identical flags. The control omits the math calls.",
                "Common literals are evenly spaced. Hard cases use fixed patterns or Python Random seeded by overload and index.",
                "After one warmup, we time seven builds and reverse the order each round.",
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
                "We increase MPFR precision until both bounds round to the same value in the result type (nearest-even).",
                "We report P99 and max ULP error for finite results and count nonfinite mismatches separately.",
            ]

    return summaries, methods, details, index


def workflow_identity():
    required = ("GITHUB_SERVER_URL", "GITHUB_REPOSITORY", "GITHUB_RUN_ID", "GITHUB_RUN_ATTEMPT", "GITHUB_SHA", "GITHUB_REF_NAME")
    if os.environ.get("GITHUB_EVENT_NAME") != "workflow_dispatch" or not all(os.environ.get(key) for key in required):
        raise ValueError("A complete manual GitHub Actions run is required")

    server, repository, run, attempt, commit, branch = (os.environ[key] for key in required)
    return commit, branch, f"{server}/{repository}/actions/runs/{run}/attempts/{attempt}"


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


def replace_report(staged, output):
    if not output.exists() and not output.is_symlink():
        staged.rename(output)
        return

    if (output.is_symlink() or not (output / "clang-intel-v1" / "README.md").is_file()
            or any(path.name not in {"README.md", "clang-intel-v1", "clang-arm64"} for path in output.iterdir())):
        raise FileExistsError(output)

    previous = staged.with_name("previous")
    output.rename(previous)
    try:
        staged.rename(output)
    except BaseException:
        previous.rename(output)
        raise


def generate(directories, output):
    if len(directories) != 2:
        raise ValueError("A full report requires both x64 and ARM64 evidence")

    identity = workflow_identity()
    campaigns = {}
    for directory in directories:
        captures, registration, batch_size, paired = read_campaign(directory, identity)
        campaigns[paired["architecture"]] = captures, registration, batch_size, paired

    targets = {"x64": "clang-intel-v1", "arm64": "clang-arm64"}
    if campaigns.keys() != targets.keys():
        raise ValueError("A full report requires both x64 and ARM64 evidence")

    with TemporaryDirectory(dir=output.parent, ignore_cleanup_errors=True) as directory:
        staged = Path(directory) / "report"
        staged.mkdir()
        links = {}
        for architecture, folder in targets.items():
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
                    "[x64](clang-intel-v1/README.md) | [ARM64](clang-arm64/README.md)", "## Index", function_index(links)]
        (staged / "README.md").write_text("\n\n".join(overview) + "\n", encoding="utf-8")
        replace_report(staged, output)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Render the complete x64 and ARM64 report for this workflow attempt.")
    parser.add_argument("--evidence", type=Path, action="append", required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    generate(args.evidence, args.output)

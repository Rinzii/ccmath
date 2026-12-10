import argparse
import csv
import json
import math
import os
from pathlib import Path
import shutil
import statistics
import subprocess
import sys
from datetime import datetime, timezone

from scipy.stats import t

import public_api
from environment import SUITE_TARGETS, sha256


CAMPAIGN = Path(__file__).resolve().parent
ROOT = CAMPAIGN.parents[1]


def run(*args):
    subprocess.run([str(arg) for arg in args], check=True)


def write_json(path, document):
    with path.open("x", encoding="utf-8") as stream:
        json.dump(document, stream, indent=2, allow_nan=False)
        stream.write("\n")


def build(compiler, destination, suites, cmake_args, comparisons, function=None):
    run("cmake", "-S", ROOT, "-B", destination, "-G", "Ninja",
        "-DCMAKE_BUILD_TYPE=Release", "-DCMAKE_CXX_STANDARD=23",
        "-DCMAKE_CXX_STANDARD_REQUIRED=ON", "-DCMAKE_CXX_EXTENSIONS=OFF",
        "-DCMAKE_CXX_FLAGS_RELEASE=-O3 -g -DNDEBUG", "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON",
        f"-DCMAKE_CXX_COMPILER={compiler}", "-DCCMATH_BUILD_EXAMPLES=OFF",
        "-DCCMATH_BUILD_TESTS=OFF", "-DCCMATH_BUILD_BENCHMARKS=ON",
        *cmake_args, "-DCCM_BENCH_ALL=OFF", "-DCCM_BENCH_BASIC=OFF", "-DCCM_BENCH_COMPARE=OFF", "-DCCM_BENCH_NEAREST=OFF",
        f"-DCCM_BENCH_POWER={'ON' if 'pow' in suites else 'OFF'}", f"-DCCM_BENCH_STANDARD_CAMPAIGN={'ON' if 'standard' in suites else 'OFF'}",
        f"-DCCM_BENCHMARK_FUNCTION={function or ''}", f"-DCCM_BENCHMARK_COMPARISONS={'ON' if comparisons else 'OFF'}")
    run("cmake", "--build", destination, "--parallel", "--target",
        *(SUITE_TARGETS[suite] for suite in suites))


def collect(binary, build_dir, destination, phase, blocks, seconds, warmup, cpu, comparisons, extra=()):
    command = [sys.executable, CAMPAIGN / "run.py", "--binary", binary,
               "--build-dir", build_dir, "--output", destination, "--phase", phase,
               "--blocks", blocks, "--min-time", seconds, "--warmup", warmup]
    if cpu is not None:
        command.extend(["--cpu", cpu])

    if not comparisons:
        command.append("--no-comparisons")

    run(*command, *extra)
    if comparisons:
        run(sys.executable, CAMPAIGN / "accuracy.py", destination / "validation",
            "--output", destination / "accuracy.json")


def block_plan(pilot, target_pct, minimum, maximum, comparisons=True):
    summary = json.loads((pilot / "analysis" / "summary.json").read_text())
    with (pilot / "analysis" / "observations.csv").open(newline="") as stream:
        observations = list(csv.DictReader(stream))

    requirements = []
    timing_requirements = []
    use_contrasts = comparisons and any(c["test"] for g in summary["groups"] for c in g["contrasts"])
    for group in summary["groups"]:
        times = {}
        for row in observations:
            if row["group"] == group["id"]:
                times.setdefault(row["implementation"], {})[int(row["block"])] = float(row["ns_per_result"])

        if not use_contrasts:
            for implementation, values in times.items():
                critical = t.ppf(0.975, len(values) - 1)
                relative_sd = statistics.stdev(values.values()) / statistics.mean(values.values())
                needed = math.ceil((critical * relative_sd / (target_pct / 100)) ** 2)
                timing_requirements.append({"group": group["id"], "implementation": implementation, "estimated_blocks": needed})

        for contrast in group["contrasts"]:
            if not contrast["test"]:
                continue

            candidate = times[contrast["candidate"]]
            reference = times[contrast["reference"]]
            if candidate.keys() != reference.keys() or len(reference) < 2:
                raise ValueError(f"Incomplete pilot pairing in {group['id']}")

            mean_reference = statistics.mean(reference.values())
            ratio = statistics.mean(candidate.values()) / mean_reference
            differences = [candidate[b] - ratio * reference[b] for b in reference]
            scale = statistics.stdev(differences) / mean_reference
            critical = t.ppf(0.975, len(differences) - 1)
            needed = math.ceil((critical * scale / (target_pct / 100)) ** 2)
            requirements.append({"group": group["id"], "candidate": contrast["candidate"],
                                 "reference": contrast["reference"], "estimated_blocks": needed})

    estimates = requirements if use_contrasts else timing_requirements
    if not estimates:
        raise ValueError(f"No pilot estimates in {pilot}")

    largest = max(row["estimated_blocks"] for row in estimates)
    target = "target_half_width_percentage_points" if use_contrasts else "target_relative_mean_half_width_pct"
    return {target: target_pct, "minimum": minimum,
            "maximum": maximum, "selected": min(maximum, max(minimum, largest)),
            "exceeds_cap": largest > maximum, "contrasts": requirements, "timings": timing_requirements}


def main():
    parser = argparse.ArgumentParser(description="Build, measure and plot a native CCMath benchmark study.")
    parser.add_argument("--phase", choices=("pilot", "confirmatory"), default="pilot")
    parser.add_argument("--compiler", action="append", help="C++ compiler, repeat to include multiple toolchains")
    parser.add_argument("--suite", choices=SUITE_TARGETS, action="append")
    parser.add_argument("--function", help="Measure one fully qualified public function in the standard suite")
    parser.add_argument("--inventory-compiler", default="clang++", help="Clang used to inventory public declarations")
    parser.add_argument("--output", type=Path, help="New directory for the complete study")
    parser.add_argument("--build-root", type=Path, default=ROOT / "out" / "benchmark-build")
    parser.add_argument("--cmake-arg", action="append", default=[])
    parser.add_argument("--no-comparisons", action="store_true",
                        help="Measure CCMath only and omit comparison libraries and numerical oracles")
    parser.add_argument("--cpu", type=int)
    parser.add_argument("--pilot-blocks", type=int, default=10)
    parser.add_argument("--pilot-seconds", type=float, default=0.015)
    parser.add_argument("--pilot-warmup", type=float, default=0.01)
    parser.add_argument("--min-blocks", type=int, default=40)
    parser.add_argument("--max-blocks", type=int, default=80)
    parser.add_argument("--min-time", type=float, default=0.1)
    parser.add_argument("--warmup", type=float, default=0.05)
    parser.add_argument("--target-half-width", type=float, default=5.0)
    args = parser.parse_args()

    durations = (args.pilot_seconds, args.pilot_warmup, args.min_time, args.warmup, args.target_half_width)
    if not all(math.isfinite(value) and value > 0 for value in durations):
        parser.error("Durations and target half-width must be positive and finite")

    if args.pilot_blocks < 6 or not 6 <= args.min_blocks <= args.max_blocks:
        parser.error("Pilot and main studies require at least six blocks, with minimum <= maximum")

    suites = list(dict.fromkeys(args.suite or (["standard"] if args.function is not None else SUITE_TARGETS)))
    if args.function is not None and suites != ["standard"]:
        parser.error("--function requires the standard suite alone")

    comparisons = not args.no_comparisons
    compilers = []
    for name in args.compiler or [os.environ.get("CXX", "c++")]:
        executable = shutil.which(name)
        if not executable:
            parser.error(f"Compiler not found: {name}")

        if any(os.path.samefile(executable, previous) for previous in compilers):
            parser.error(f"Duplicate compiler: {name}")

        compilers.append(executable)

    declarations = None
    if "standard" in suites:
        declarations = public_api.inventory(args.inventory_compiler)
        try:
            functions = public_api.select_functions(declarations["functions"], args.function)
        except ValueError as error:
            parser.error(str(error))

    stamp = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%S%fZ")
    destination = (args.output or ROOT / "out" / "benchmark-study" / stamp).resolve()
    destination.mkdir(parents=True, exist_ok=False)
    write_json(destination / "design.json", {
        **{key: str(value) if isinstance(value, Path) else value for key, value in vars(args).items()},
        "compilers": compilers, "suites": suites, "created_utc": stamp,
        "sample_size_rule": ("Maximum pilot paired delta-method estimate across prespecified tests, "
                             "bounded by min/max blocks. Pointwise 95% half-width in percentage points. "
                             "With no prespecified contrast, target the relative half-width on each mean elapsed time."
                             if comparisons else "Maximum pilot estimate for a pointwise 95% relative half-width "
                             "on mean elapsed time, bounded by min/max blocks."),
    })

    if declarations is not None:
        write_json(destination / "public-api.json", declarations)

    registrations = {}
    measurements = []
    for index, compiler in enumerate(compilers, 1):
        label = f"{index}-{Path(compiler).name}"
        build_dir = args.build_root.resolve() / label
        build(compiler, build_dir, suites, args.cmake_arg, comparisons, args.function)
        for suite in suites:
            executable = SUITE_TARGETS[suite] + (".exe" if os.name == "nt" else "")
            binary = build_dir / "benchmarks" / executable
            if suite == "standard":
                model = json.loads(subprocess.check_output([binary, "--describe"]))
                registrations[label] = public_api.coverage_report(functions, model)

            measurements.append((suite, label, build_dir, binary))

    for suite, label, build_dir, binary in measurements:
        pilot = destination / label / suite / "pilot"
        pilot.parent.mkdir(parents=True)
        collect(binary, build_dir, pilot, "pilot", args.pilot_blocks,
                args.pilot_seconds, args.pilot_warmup, args.cpu, comparisons,
                ["--target-relative-ci-half-width-pct", args.target_half_width])

    for suite in suites:
        pilots = [destination / label / suite / "pilot" for measured, label, _, _ in measurements if measured == suite]
        run(sys.executable, CAMPAIGN / "analyze.py", *pilots)

    if args.phase == "confirmatory":
        designs = {}
        families = {suite: [] for suite in suites}
        for suite, label, _, _ in measurements:
            pilot = destination / label / suite / "pilot"
            designs[f"{label}/{suite}"] = block_plan(pilot, args.target_half_width, args.min_blocks, args.max_blocks, comparisons)
            families[suite].append(sha256(pilot / "plan.json"))

        for suite, label, _, _ in measurements:
            designs[f"{label}/{suite}"]["family_members"] = sorted(families[suite])

        write_json(destination / "sample-size.json", designs)
        for suite, label, build_dir, binary in measurements:
            directory = destination / label / suite
            blocks = designs[f"{label}/{suite}"]["selected"]
            collect(binary, build_dir, directory / "confirmatory", "confirmatory", blocks,
                    args.min_time, args.warmup, args.cpu, comparisons,
                    ["--pilot", directory / "pilot", "--family-members", *families[suite], "--target-relative-ci-half-width-pct",
                     args.target_half_width, "--sample-size-rationale",
                     "Fixed before collection using the independent pilot and bounds in sample-size.json."])

    for suite in suites:
        roots = [destination / label / suite / args.phase for measured, label, _, _ in measurements if measured == suite]
        if args.phase == "confirmatory":
            run(sys.executable, CAMPAIGN / "analyze.py", *roots)

        run(sys.executable, CAMPAIGN / "plot.py", *roots, "--output", destination / "figures" / suite)

    if registrations:
        for label, inventory in registrations.items():
            analysis = destination / label / "standard" / args.phase / "analysis" / "summary.json"
            summary = json.loads(analysis.read_text())
            measured = {case["name"] for group in summary["groups"] for case in group["timings"]}
            for symbol, entry in inventory["functions"].items():
                missing = set(entry["cases"]) - measured
                if missing:
                    raise ValueError(f"{label}: {symbol} is missing measured cases {sorted(missing)}")

        coverage = {"phase": args.phase, "compilers": registrations}
        if args.function is not None:
            coverage["function"] = args.function
        write_json(destination / "coverage.json", coverage)

    print(destination)


if __name__ == "__main__":
    main()

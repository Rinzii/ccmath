import csv
from functools import cache
from hashlib import sha256
import json
import math
from shutil import copyfile

import function_inputs
import report_timing
from paired_profiles import BLOCKS, BOOTSTRAP_SAMPLES, MINIMUM_CALLS, MIXES, TARGETS, corpora, profile_names, registered_vendor, selected_functions


POW_PANELS = (
    ("Runtime input mixes", (("repository", "Repository mix"), ("generic", "Noninteger mix"),
                             ("ordinary", "Fresh ordinary"), ("rare", "2% squares or roots"))),
    ("Input order and fixed exponents", (("grouped", "Grouped control"), ("shuffled", "Shuffled control"),
                                         ("square", "Squares only"), ("sqrt", "Square roots"))),
    ("Repository workloads", (("stock", "Ordinary"), ("wide", "Wide range"),
                              ("large", "Large exponents"), ("integers", "Integer exponents"))),
    ("Hard inputs", (("difficult", "Hard mix"), ("near_one", "Bases near one"), ("subnormal", "Subnormal outputs"),
                     ("ties", "Exact ties"), ("midpoints", "Near midpoints"))),
)


def read_timings(path, manifest):
    operation = manifest["operation"]
    if sha256(path.read_bytes()).hexdigest() != manifest["timings_sha256"]:
        raise ValueError(f"The {operation} timings do not match the measurement manifest")

    vendor = manifest["vendor"]
    libraries = {"ccmath": report_timing.GENERIC, "std": f"std::{operation}"}
    if vendor != "none" or operation == "pow":
        if vendor != TARGETS[manifest["architecture"]][1]:
            raise ValueError(f"Incorrect vendor for {operation} on {manifest['architecture']}")

        libraries[vendor] = report_timing.library_name(f"{vendor}_libm")

    profiles = profile_names(operation, manifest["input_profile"])
    if list(profiles) != manifest["profiles"]:
        raise ValueError(f"Unexpected {operation} workload selection")

    with path.open(encoding="utf-8", newline="") as stream:
        rows = {}
        for row in csv.DictReader(stream):
            key = row["profile"], row["kernel"]
            if key in rows:
                raise ValueError(f"Duplicate {operation} measurement for {key}")

            rows[key] = row

    if rows.keys() != {(profile, kernel) for profile in profiles for kernel in libraries}:
        raise ValueError(f"Incomplete {operation} workload comparisons")

    cases = {}
    for profile in profiles:
        baseline = float(rows[profile, "ccmath"]["median_ns"])
        variants = {}
        for kernel, library in libraries.items():
            row = rows[profile, kernel]
            low, value, high = (float(row[key]) for key in ("ci_low_ns", "median_ns", "ci_high_ns"))
            if not 0 < low <= value <= high < math.inf:
                raise ValueError(f"Invalid {operation} timing interval for {profile} and {kernel}")

            change = float(row["ccmath_vs_kernel_time_pct"])
            bounds = float(row["ci_low_pct"]), float(row["ci_high_pct"])
            if not (-math.inf < bounds[0] <= bounds[1] < math.inf and
                    math.isclose(change, 100 * (baseline / value - 1), abs_tol=1e-9)):
                raise ValueError(f"Invalid {operation} comparison for {profile} and {kernel}")

            variants[library] = {"library": library, "latency": value, "interval": (low, high), "changeInterval": bounds}

        cases[profile] = variants

    return cases


def load(directory):
    root = directory / "profiles"
    operations = selected_functions(directory / "registration.json")
    if not operations or sorted(path.name for path in root.iterdir() if path.is_dir()) != list(operations):
        raise ValueError("Paired workloads must match the registered generic functions")

    measurements = {}
    for operation, providers in operations.items():
        folder = root / operation
        manifest = json.loads((folder / "manifest.json").read_bytes())
        if manifest["operation"] != operation:
            raise ValueError(f"Expected {operation} measurements in {folder}")

        if manifest["vendor"] != registered_vendor(manifest["architecture"], providers):
            raise ValueError(f"Paired providers for {operation} differ from the registration")

        measurements[operation] = manifest

    first = next(iter(measurements.values()))
    fields = ("architecture", "platform", "compiler", "commit", "branch", "runUrl", "cpus", "binary_sha256",
              "input_profile", "blocks", "minimum_calls", "bootstrap_samples")
    if any(row[key] != first[key] for row in measurements.values() for key in fields):
        raise ValueError("Paired workload measurements belong to different campaigns")

    target = "AArch64" if first["architecture"] == "arm64" else "x64"
    return dict(first, source=f"Native Linux {target}", testbed="GitHub runner", directory=root, measurements=measurements)


@cache
def expected_corpora(operation, selection):
    return {f"{name}.pairs": sha256(pairs.astype("<f8", copy=False).tobytes()).hexdigest()
            for name, pairs in corpora(operation, selection)}


def check_complete(profiles):
    expected = set(function_inputs.WORKLOADS) | {"pow"}
    if profiles["measurements"].keys() != expected or profiles["input_profile"] != "all":
        raise ValueError("Expected all paired workloads for every generic function")

    if (profiles["blocks"], profiles["minimum_calls"], profiles["bootstrap_samples"]) != (BLOCKS, MINIMUM_CALLS, BOOTSTRAP_SAMPLES):
        raise ValueError("Incomplete paired workload sampling")

    for operation, manifest in profiles["measurements"].items():
        if manifest.get("corpus_sha256") != expected_corpora(operation, "all"):
            raise ValueError(f"Unexpected paired workload inputs for {operation} on {profiles['architecture']}")


def check_campaign(profiles, campaign):
    native = "platform" in campaign
    architecture = "arm64" if native else "x64"
    compiler = campaign["compiler"].split()
    if (profiles["architecture"] != architecture or profiles["platform"] != "Linux" or not profiles.get("runUrl")
            or len(compiler) != 2 or compiler[0] not in {"clang", "clang++", "clang++-18"}
            or profiles["compiler"] != "clang " + compiler[1]
            or any(profiles[key] != campaign[key] for key in ("commit", "branch", "runUrl"))
            or (native and profiles["cpus"] != campaign["cpus"])):
        raise ValueError("The paired workloads belong to a different campaign")


def panels(operation):
    if operation == "pow":
        return POW_PANELS[:2], POW_PANELS[2:]

    common, hard = function_inputs.WORKLOADS[operation]
    mixes = (("Input mixes and order", MIXES),)
    individual = (("Common inputs", common), ("Hard inputs", (("difficult", "Hard mix"), *hard)))
    return mixes, individual


def mix_description(operation):
    if operation == "pow":
        return ("The repository mix gives equal weight to the four repository workloads. The noninteger mix uses 50% ordinary inputs, "
                "25% wide-range inputs and 25% large exponents. The 2% mix replaces 1% of ordinary exponents with 2 and 1% with 0.5. "
                "Grouped and shuffled use the same pairs, with 50% ordinary powers, 25% squares and 25% square roots. "
                "The squares and square roots also load their exponents at runtime.",)

    first, second, third, fourth = (label.lower() for _, label in function_inputs.WORKLOADS[operation][0])
    return (f"The common mix gives equal weight to {first}, {second}, {third} and {fourth}.",
            f"The 2% mix uses 98% {first}, 1% {second} and 1% {third}.",
            f"Grouped and shuffled use the same inputs, with 50% {first}, 25% {second} and 25% {third}.")


def render(profiles, output):
    source = dict(profiles, measurement="Runtime", unit="ns", timingLabel="ns / call", statistic="median",
                  repetitions=profiles["blocks"], target=profiles["source"])
    notes = [
        f"{source['testbed']} | {source['target']} | {source['compiler']} | {source['cpus'][0]}",
        f"Each binary64 workload runs in {source['blocks']} paired rounds with at least {source['minimum_calls']:,} calls per timed batch. "
        "Each implementation gets the same inputs and warmup. All call orders occur equally often.",
        f"Bars show median nanoseconds per call. The 95% intervals use {source['bootstrap_samples']:,} paired bootstrap samples. "
        "Percentages use the other library's median as the denominator. These timings are separate from the summary means.",
    ]
    vendor = report_timing.library_name(TARGETS[profiles["architecture"]][1] + "_libm")
    missing = [op for op, row in profiles["measurements"].items() if row["vendor"] == "none"]
    if missing:
        notes.append(f"{vendor} had no matching binary64 entry point for {', '.join(missing)}.")

    index = {}
    sections = ["## Detailed workloads"]
    for operation, manifest in profiles["measurements"].items():
        csv_path = profiles["directory"] / operation / "timings.csv"
        cases = read_timings(csv_path, manifest)
        folder = output / "profiles" / operation
        folder.mkdir(parents=True)
        copyfile(csv_path, folder / csv_path.name)

        sections.extend([f"### Detailed {operation} workloads", f"[Source timings (CSV)](profiles/{operation}/timings.csv)"])
        if operation != "pow" and manifest["input_profile"] == "all":
            sections.append(function_inputs.DESCRIPTIONS[operation])

        mixes, individual = panels(operation)
        for filename, title, groups in (("mixes", "Input mixes", mixes), ("diagnostics", "Individual workloads", individual)):
            chart = []
            for heading, workloads in groups:
                comparisons = [(label, report_timing.GENERIC, cases[key]) for key, label in workloads if key in cases]
                if comparisons:
                    chart.append((heading, comparisons))

            if not chart:
                continue

            recipes = mix_description(operation) if filename == "mixes" else ()
            figure = report_timing.grouped_figure(source, f"Generic {operation}", chart, recipes if operation != "pow" else ())
            figure.savefig(folder / f"{filename}.png", dpi=150)
            report_timing.plt.close(figure)

            heading = f"{operation} {title.lower()}"
            label = "Mixes, squares and roots" if operation == "pow" and filename == "mixes" else title
            index.setdefault(title, {})[operation] = f"[{label}](#{heading.replace(' ', '-')})"
            sections.append(f"#### {heading}")
            if filename == "mixes":
                sections.append(" ".join(recipes))
            elif "difficult" in cases:
                sections.append("The hard mix shuffles the inputs from all four hard workloads together.")

            labels = ", ".join(label for _, comparisons in chart for label, _, _ in comparisons)
            sections.extend([f"![{operation} runtime for {labels}](profiles/{operation}/{filename}.png)",
                             "[Back to top](#ccmath-benchmarks)"])

    return notes, index, sections

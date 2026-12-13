import csv
from functools import cache
from hashlib import sha256
import json
import math
from shutil import copyfile

import function_inputs
import report_timing
from paired_profiles import BLOCKS, BOOTSTRAP_SAMPLES, DATASETS, MINIMUM_CALLS, MIXES, TARGETS, check_owners, corpora
from paired_profiles import encode_schedule, kernel_order, profile_names, registered_vendor, schedule, selected_functions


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
    if (vendor != "none" or operation == "pow") and vendor != TARGETS[manifest["architecture"]][1]:
        raise ValueError(f"Incorrect vendor for {operation} on {manifest['architecture']}")

    kernels = kernel_order(vendor)
    if manifest.get("kernels") != list(kernels):
        raise ValueError(f"Expected paired kernels {kernels} for {operation}")

    libraries = {"ccmath": report_timing.GENERIC}
    for kernel in kernels[1:]:
        libraries[kernel] = report_timing.library_name(f"{vendor}_libm" if kernel == vendor else kernel)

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

    expected = {(profile, kernel) for profile in profiles for kernel in libraries}
    if rows.keys() != expected:
        raise ValueError(f"Incomplete {operation} workload comparisons: missing {sorted(expected - rows.keys())}, "
                         f"unexpected {sorted(rows.keys() - expected)}")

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

        if manifest["vendor"] != registered_vendor(manifest["architecture"], operation, providers):
            raise ValueError(f"Paired providers for {operation} differ from the registration")

        check_owners(manifest.get("owners", {}))
        measurements[operation] = manifest

    first = next(iter(measurements.values()))
    fields = ("architecture", "platform", "compiler", "commit", "branch", "runUrl", "cpus", "binary_sha256", "owners",
              "input_profile", "blocks", "minimum_calls", "bootstrap_samples")
    if any(row[key] != first[key] for row in measurements.values() for key in fields):
        raise ValueError("Paired workload measurements belong to different campaigns")

    target = "AArch64" if first["architecture"] == "arm64" else "x64"
    return dict(first, source=f"Native Linux {target}", testbed="GitHub runner", directory=root, measurements=measurements)


@cache
def expected_corpora(operation, selection):
    return {f"{name}.pairs": sha256(pairs.astype("<f8", copy=False).tobytes()).hexdigest()
            for name, pairs in corpora(operation, selection)}


@cache
def expected_schedule(operation, selection, count):
    plan = schedule(operation, profile_names(operation, selection), count)
    return sha256(encode_schedule(plan).encode()).hexdigest()


def check_complete(profiles):
    expected = set(function_inputs.WORKLOADS) | {"pow"}
    if profiles["measurements"].keys() != expected or profiles["input_profile"] != "all":
        raise ValueError("Expected all paired workloads for every generic function")

    if (profiles["blocks"], profiles["minimum_calls"], profiles["bootstrap_samples"]) != (BLOCKS, MINIMUM_CALLS, BOOTSTRAP_SAMPLES):
        raise ValueError("Incomplete paired workload sampling")

    for operation, manifest in profiles["measurements"].items():
        if manifest.get("corpus_sha256") != expected_corpora(operation, "all"):
            raise ValueError(f"Unexpected paired workload inputs for {operation} on {profiles['architecture']}")

        count = len(kernel_order(manifest["vendor"]))
        if manifest.get("schedule_sha256") != expected_schedule(operation, "all", count):
            raise ValueError(f"Unexpected paired workload schedule for {operation} on {profiles['architecture']}")


def check_campaign(profiles, campaign):
    native = "platform" in campaign
    architecture = "arm64" if native else "x64"
    compiler, _, version = campaign["compiler"].partition(" ")
    if campaign["kind"] == "compile":
        parts = version.split(".")
        matches = (compiler == "g++-13" and len(parts) == 3 and parts[0] == "13" and all(part.isdecimal() for part in parts)
                   and (native or campaign["testbed"] == "intel-v1-compile-gcc"))
    else:
        matches = compiler in {"clang", "clang++", "clang++-18"} and profiles["compiler"] == "clang " + version

    if (profiles["architecture"] != architecture or profiles["platform"] != "Linux" or not profiles.get("runUrl")
            or not matches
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


def render(profiles, output):
    source = dict(profiles, measurement="Runtime", unit="ns", timingLabel="ns / call", statistic="median",
                  repetitions=profiles["blocks"], target=profiles["source"])
    notes = [
        f"{source['testbed']} | {source['target']} | {source['compiler']} | {source['cpus'][0]}\n",
        f"We run {source['blocks']} rounds with identical inputs and warmups, at least {source['minimum_calls']:,} calls per batch. "
        f"We rotate through every call order equally across {DATASETS} datasets.",
        f"We show median ns per call and 95% intervals from {source['bootstrap_samples']:,} paired bootstrap samples. "
        "Percentages compare CCMath's time to each library's median. Gray means the interval includes zero.",
    ]
    vendor = report_timing.library_name(TARGETS[profiles["architecture"]][1] + "_libm")
    missing = [op for op, row in profiles["measurements"].items() if row["vendor"] == "none"]
    if missing:
        notes.append(f"\n{vendor} has no matching double implementation for {', '.join(missing)}.")

    notes.append("\n### Input mixes\n")
    if profiles["input_profile"] != "hard":
        if profiles["measurements"].keys() - {"pow"}:
            notes.append("- Except for pow, we mix the four common workloads equally. In chart order, the 2% mix uses "
                         "98%, 1%, 1%, and 0%. Grouped and shuffled use the same inputs split 50%, 25%, 25%, and 0%.")
        if "pow" in profiles["measurements"]:
            notes.append("- For pow, we load exponents at runtime. The repository mix weights all four workloads equally. "
                         "The noninteger mix uses 50% ordinary inputs, 25% wide-range inputs and 25% large exponents. "
                         "The 2% mix uses 98% ordinary powers, 1% squares and 1% square roots. "
                         "Grouped and shuffled use the same 50% ordinary powers, 25% squares, and 25% square roots.")

    if profiles["input_profile"] != "common":
        notes.append("- For the hard mix, we shuffle all inputs from the four hard workloads.")

    index = {}
    sections = ["## Detailed workloads"]
    for operation, manifest in profiles["measurements"].items():
        csv_path = profiles["directory"] / operation / "timings.csv"
        cases = read_timings(csv_path, manifest)
        folder = output / "profiles" / operation
        folder.mkdir(parents=True)
        copyfile(csv_path, folder / csv_path.name)

        sections.extend([f"### Detailed {operation} workloads",
                         f"[Source timings (CSV)](profiles/{operation}/timings.csv) | [Input mixes](#input-mixes)"])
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

            figure = report_timing.grouped_figure(source, f"Generic {operation}", chart)
            figure.savefig(folder / f"{filename}.png", dpi=150)
            report_timing.plt.close(figure)

            heading = f"{operation} {title.lower()}"
            label = "Mixes, squares and roots" if operation == "pow" and filename == "mixes" else title
            index.setdefault(title, {})[operation] = f"[{label}](#{heading.replace(' ', '-')})"
            sections.append(f"#### {heading}")
            labels = ", ".join(label for _, comparisons in chart for label, _, _ in comparisons)
            sections.extend([f"![{operation} runtime for {labels}](profiles/{operation}/{filename}.png)",
                             "[Back to top](#ccmath-benchmarks)"])

    return notes, index, sections

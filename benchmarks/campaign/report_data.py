from collections import defaultdict
from hashlib import sha256
import json
import math
import os

import environment
import report_accuracy
import shards
from run import InterruptedMeasurement, UNITS_PER_SECOND, read_json, speed_change, speed_tenths, verify_block, wall_gap_seconds
from suite import (BLOCK_ATTEMPTS, DEFAULT, POINTER, VERSION, baseline_for, bootstrap_draws, check_call_paths,
                   observations, paired_blocks, paired_speedup, schedule, summarize)
from suite_accuracy import quality_by_case, quality_for, verify_paths


PROVIDERS = {
    DEFAULT: "CCMath default", "ccmath_generic": "CCMath generic", "ccmath_deterministic": "CCMath deterministic",
    "ccmath_simd": "CCMath SIMD packs", "ccmath_no_simd": "CCMath runtime SIMD off",
    "platform": "C++ standard library", "boost_math": "Boost.Math", "gcem": "GCEM",
    POINTER: "CCMath (indirect call)", "glibc_libm": "GNU libm", "llvm_libc": "LLVM libm", "arm_libm": "Arm Optimized Routines",
    "musl": "musl", "core_math": "CORE-MATH", "amd_libm": "AMD LibM", "intel_libm": "Intel LibM", "openlibm": "OpenLibm",
}
PALETTE = {
    DEFAULT: ("#1c54cb", "#74b4ff", "solid"),
    "ccmath_generic": ("#c45200", "#ff9637", "up"),
    "ccmath_deterministic": ("#006b4f", "#4cd6aa", "dot"),
    "ccmath_simd": ("#b72c95", "#f47ec5", "cross"),
    "ccmath_no_simd": ("#455a73", "#b8cbeb", "grid"),
    "platform": ("#7c40bc", "#c499ff", "horizontal"),
    POINTER: ("#123c87", "#9ec9ff", "dot"),
    "glibc_libm": ("#8a6f00", "#dcf44b", "cross"),
    "llvm_libc": ("#007e9c", "#4ae0ff", "vertical"),
    "amd_libm": ("#c61047", "#ff646a", "grid"),
    "arm_libm": ("#348613", "#8fc939", "grid"),
    "intel_libm": ("#262063", "#7a87eb", "dot"),
    "core_math": ("#600e74", "#eb5dff", "up"),
    "musl": ("#202725", "#dce1df", "horizontal"),
    "openlibm": ("#844200", "#ffcb65", "down"),
    "boost_math": ("#780a38", "#ffb0bd", "vertical"),
    "gcem": ("#635a72", "#90a1ab", "grid"),
}
TYPES = {"f32": "float", "f64": "double", "ld": "long double"}
FAMILIES = {"basic": "Basic operations", "power": "Powers and roots", "trig": "Trigonometry", "hyper": "Hyperbolic functions",
            "expo": "Exponentials and logarithms", "fmanip": "Floating-point operations", "nearest": "Rounding",
            "compare": "Comparisons", "misc": "Other functions", "application": "Applications"}
MODES = ("throughput", "latency")
FEATURED = ("sin", "cos", "tan", "exp", "exp2", "log", "log2", "pow", "sqrt", "cbrt", "hypot", "fmod")
PREVIEW = ("sin", "cos", "sqrt", "pow", "exp", "log", "hypot")
COMPARISONS = (DEFAULT, "ccmath_generic", "ccmath_deterministic", "platform")
MATH_LIBRARIES = tuple(key for key in PROVIDERS if key != POINTER and baseline_for(key) == POINTER)
MARKS = {"faster": "+", "slower": "−"}
INKS = {"faster": "#006148", "slower": "#963800", "warning": "#9B1849"}
TINTS = {"faster": "#DDF5EB", "slower": "#FFE9DB", "warning": "#FBE5EF"}
WARNINGS = ("over 1 ULP", "disagreement")
PROFILES = {"ordinary": "Common", "holdout": "Second draw", "hard": "Difficult", "transition": "Boundaries",
            "stratified": "Exponent range", "classes": "Floating-point classes", "repeated": "Repeated", "grouped": "Grouped",
            "shuffled": "Shuffled", "edge_heavy": "Edge-heavy", "difficult": "Adversarial",
            "mix": "Alternative mix", "rare": "Rare paths", "application": "Applications, uniform",
            "structured": "Applications, correlated"}


def canonical(row):
    if row["family"] == "control":
        return False

    if row["family"] == "application":
        return True

    suffix = {"f32": "_f32", "f64": "", "ld": "_ld"}.get(row["precision"])

    if suffix is None:
        return False

    name = row["symbol"].removeprefix("ccm::")

    return row["case_id"] in {name + suffix, "hypot3" + suffix, "nanf", "nanl"}


def check_files(directory, manifest):
    if manifest["version"] != VERSION or not manifest.get("completed"):
        raise ValueError(f"Unsupported or incomplete benchmark run in {directory}")

    files = environment.evidence_hashes(directory)

    if files != manifest["files"] or ("shard" not in manifest and files["corpus.json"] != manifest["corpus_sha256"]):
        raise ValueError(f"Changed or missing evidence in {directory}")


def profile_effects(cases, samples, config):
    comparisons = {"shuffled": "grouped", "hard": "ordinary", "structured": "ordinary"}
    draws = bootstrap_draws(config["blocks"], config["resamples"], config["seed"])
    effects = {}

    for key, row in cases.items():
        reference = comparisons.get(row["profile"])

        if not reference or not canonical(row):
            continue

        baseline = cases.get((row["precision"], row["case_id"] + "_" + reference, row["measurement"], row["variant"]))

        if not baseline or baseline["batch_size"] != row["batch_size"]:
            raise ValueError(f"Unmatched input profiles for {key}")

        effects[key] = paired_speedup(samples[baseline["name"]], samples[row["name"]], draws)

    return effects


def verify_rejections(directory, plan, read_job):
    if not directory.exists():
        return 0

    checked = set()

    for block, jobs in paired_blocks(plan):
        for attempt in range(1, BLOCK_ATTEMPTS):
            folder = directory / f"{block}-{attempt}"

            if not folder.exists():
                break

            if set(folder.iterdir()) != {folder / f"{index}.json" for index, _ in jobs}:
                raise ValueError(f"Incomplete rejected block in {folder}")

            interrupted = False

            for index, job in jobs:
                try:
                    read_job(folder, index, job)
                except InterruptedMeasurement:
                    interrupted = True

            if not interrupted:
                raise ValueError(f"Rejected a valid paired block in {folder}")

            checked.add(folder)

    if checked != set(directory.iterdir()):
        raise ValueError("Unexpected rejected block or skipped attempt")

    return len(checked)


def verify_metrics(directory, manifest, registration, metrics, accuracy):
    config = manifest["configuration"]
    plan = read_json(directory / "schedule.json")

    if plan != list(schedule(registration, config["blocks"], config["seed"])):
        raise ValueError("Schedule differs from the recorded randomization")

    cases = {}
    names = set()

    for mode, model in registration.items():
        if model["standard_library"] != manifest["standard_library"]:
            raise ValueError(f"Inconsistent standard library for {mode}")

        check_call_paths(model["cases"])

        for row in model["cases"]:
            key = row["precision"], row["workload"], row["measurement"], row["variant"]

            if key in cases or row["name"] in names or row["variant"] not in PROVIDERS:
                raise ValueError(f"Unexpected or duplicate registration for {key}")

            cases[key] = row
            names.add(row["name"])

    def read_job(folder, index, job):
        expected = {"compiler": manifest["compiler"], "library_version": manifest["google_benchmark"],
                    "rounding": "nearest", "timing_backend": "google_benchmark",
                    **{key: json.dumps(registration[job["mode"]][key]) for key in ("ftz", "daz")}}

        return verify_block(folder / f"{index}.json", job["cases"], job["block"], manifest["files"]["schedule.json"], expected)

    rejected = verify_rejections(directory / "rejected", plan, read_job)
    delayed = 0
    longest_gap = 0
    cpu_totals = set()
    raw = {row["name"]: {field: [None] * config["blocks"] for field in ("cpu", "iterations", "position")} for row in cases.values()}
    positions = [0] * config["blocks"]
    by_name = {row["name"]: row for row in cases.values()}

    for index, job in enumerate(plan):
        block = read_job(directory / "raw", index, job)

        for row in block["benchmarks"]:
            if row["run_type"] != "iteration":
                continue

            delayed += row["real_time"] > 1.10 * row["cpu_time"]
            longest_gap = max(longest_gap, wall_gap_seconds(row))
            cpu_totals.add(round(row["cpu_time"] * row["iterations"] * (1e9 / UNITS_PER_SECOND[row["time_unit"]])))
            sample = raw[row["name"]]
            count = by_name[row["name"]]["batch_size"]
            positions[job["block"]] += 1
            sample["position"][job["block"]] = positions[job["block"]]
            sample["cpu"][job["block"]] = row["cpu_time"] * (1e9 / UNITS_PER_SECOND[row["time_unit"]]) / count
            sample["iterations"][job["block"]] = row["iterations"]

    samples, counts = observations(directory, plan, by_name, config["blocks"], config["counters"])
    pairs = quality_by_case(accuracy)
    estimates = summarize(by_name, samples, counts, pairs, config["resamples"], config["seed"])

    if len(metrics) != len(estimates) or not metrics:
        raise ValueError("Incomplete measurements")

    for row, estimate in zip(metrics, estimates, strict=True):
        key = row["precision"], row["workload"], row["measurement"], row["variant"]
        source = cases[key]
        speedup = row.get("speedup")

        if (not isinstance(speedup, list) or len(speedup) != 3 or
                not all(math.isclose(a, b, rel_tol=32 * math.ulp(1.0)) for a, b in zip(speedup, estimate["speedup"], strict=True)) or
                dict(row, speedup=estimate["speedup"]) != estimate):
            raise ValueError(f"Summary disagrees with raw measurements for {key}")

        row["speedup"] = estimate["speedup"]
        summary = quality_for(pairs, source)
        changed = bool(summary and summary.get("different_outputs"))

        if report_accuracy.eligible(source, None, suite=True, all_profiles=changed):
            floating = [c for c, typ in zip(source["channels"], source["output_types"], strict=True)
                        if typ in ("f32", "f64", "ld")]

            if (not summary or summary["input_sha256"] != source["input_sha256"] or summary != row["accuracy"]
                    or sorted(summary["channels"]) != sorted(floating)):
                raise ValueError(f"Mismatched accuracy and timing for {key}")
        elif row["accuracy"] is not None:
            raise ValueError(f"Unexpected accuracy result for {key}")

    checked = {}

    for entry in read_json(directory / "checksums.json"):
        key = entry["precision"], entry["workload"], "throughput", entry["variant"]
        companion = entry["precision"], entry["workload"], "latency", entry["variant"]

        if (key not in cases or key in checked or entry["checked_latency"] != (companion in cases)
                or len(entry["outputs"]) != len(cases[key]["output_types"])):
            raise ValueError(f"Unmatched output check for {key}")

        checked[key] = entry

    if len(checked) != sum(key[2] == "throughput" for key in cases):
        raise ValueError("Incomplete output checks")

    verify_paths(directory, accuracy, cases, checked)
    timing = {"observations": len(cases) * config["blocks"], "over_10_percent": delayed, "max_gap_seconds": longest_gap}

    if rejected:
        timing["rejected_blocks"] = rejected

    step = math.gcd(*cpu_totals)

    if len(cpu_totals) > 1 and step >= 1_000_000:
        timing["cpu_step_ms"] = step / 1e6

    for name, values in samples.items():
        raw[name]["wall"] = values

    return timing, profile_effects(cases, samples, config), {key: raw[row["name"]] for key, row in cases.items()}


def library_info(build, manifest, registration):
    settings = build["settings"]
    symbols = defaultdict(set)

    for row in registration[DEFAULT]["cases"]:
        if "source_symbol" in row:
            symbols[row["variant"]].add(row["source_symbol"])

    libraries = {}

    for key, entry in build["references"].items():
        name = "AOCL" if key == "amd_libm" else key.upper()
        version = settings.get(f"CCMATH_BENCH_{name}_REVISION")

        if key == "glibc_libm":
            version = manifest["runtime_library"]
        elif key in ("boost_math", "gcem"):
            version = entry["source"].removeprefix(PROVIDERS[key] + " ")
        elif settings.get(f"CCM_BENCH_{name}") or settings.get(f"FETCHCONTENT_SOURCE_DIR_CCM_BENCH_{name}_SOURCE"):
            version = "Local override"
        elif version and key == "core_math":
            version = "core-math-sys " + version

        if version and len(version) == 40 and all(c in "0123456789abcdef" for c in version):
            version = version[:12]

        libraries[key] = {"version": version, "symbols": len(symbols[key]), "sha256": entry.get("sha256")}

    return libraries


def checked_inputs(audit, metrics):
    if audit.keys() != {row["workload"] for row in metrics}:
        raise ValueError("Input audit does not cover the timed workloads")

    for row in metrics:
        sample = audit[row["workload"]]

        if (sample["sha256"] != row["input_sha256"] or sample["count"] != row["batch_size"]
                or sample["profile"] != row["profile"] or sample["case"] != row["case_id"]
                or sample["precision"] != row["precision"] or not 1 <= sample["distinct"] <= sample["count"]):
            raise ValueError(f"Input audit disagrees with timings for {row['workload']}")

    return audit


def build_name(manifest):
    host = manifest["host"]
    system = "macOS" if host["system"] == "Darwin" else host["system"]
    machine = host["machine"].lower()

    if "target_arch" in host:
        machine = host["target_arch"]
    elif system == "macOS" and "-arch" in manifest["flags"]:
        machine = manifest["flags"][manifest["flags"].index("-arch") + 1]

    arch = {"x86_64": "x64", "amd64": "x64", "aarch64": "arm64"}.get(machine, machine)
    translation = " via Rosetta" if host.get("rosetta") else ""

    return f"{system} {arch}{translation}, {manifest['compiler']}"


def measurement_directories(directory, manifest, registration):
    if "parts" not in manifest:
        yield directory, manifest, registration

        return

    count = manifest["parts"]
    placement = shards.assignment(registration, count)

    if manifest["placement"] != placement:
        raise ValueError("Function assignment differs from the build")

    parts = [directory.with_name(f"{directory.name}-part-{i}") for i in range(1, count + 1)]

    if set(parts) != set(directory.parent.glob(directory.name + "-part-*")):
        raise ValueError(f"Missing or unexpected shards for {directory.name}")

    digest = environment.sha256(directory / "manifest.json")

    for i, folder in enumerate(parts, 1):
        worker = read_json(folder / "manifest.json")
        check_files(folder, worker)

        if worker.get("parent") != digest or worker.get("shard") != i:
            raise ValueError(f"Wrong build or duplicate shard in {folder}")

        fields = ("version", "commit", "workflow", "attempt", "flags", "parts", "placement", "runtime_library",
                  "standard_library", "corpus_sha256", "long_double", "simd", "dirty", "runner", "compile_compiler",
                  "compile_repetitions")
        settings = dict(worker["configuration"], counters=[])

        if settings != manifest["configuration"] or any(worker[field] != manifest[field] for field in fields):
            raise ValueError(f"Worker settings differ from the build in {folder}")

        yield folder, worker, shards.select(registration, placement, i)


def read_measurements(directory, manifest, registration):
    metrics = []
    reference = {}
    probes = []
    workers = []
    timing = {"observations": 0, "over_10_percent": 0, "max_gap_seconds": 0}

    for folder, worker, assigned in measurement_directories(directory, manifest, registration):
        for key in ("compiler", "google_benchmark"):
            if worker[key] != manifest.setdefault(key, worker[key]):
                raise ValueError(f"Inconsistent {key} in {folder}")

        rows = read_json(folder / "metrics.json")
        accuracy = read_json(folder / "accuracy.json") if "accuracy.json" in worker["files"] else {}

        if accuracy:
            if reference and reference != accuracy["reference"]:
                raise ValueError("Inconsistent accuracy references")

            reference = accuracy["reference"]

        diagnostics, effects, raw = verify_metrics(folder, worker, assigned, rows, accuracy)

        for key in ("observations", "over_10_percent"):
            timing[key] += diagnostics[key]

        if "rejected_blocks" in diagnostics:
            timing["rejected_blocks"] = timing.get("rejected_blocks", 0) + diagnostics["rejected_blocks"]

        timing["max_gap_seconds"] = max(timing["max_gap_seconds"], diagnostics["max_gap_seconds"])

        if "cpu_step_ms" in diagnostics:
            timing["cpu_step_ms"] = max(timing.get("cpu_step_ms", 0), diagnostics["cpu_step_ms"])

        for row in rows:
            key = row["precision"], row["workload"], row["measurement"], row["variant"]
            row["blocks"] = raw[key]

            if key in effects:
                row["input_change"] = effects[key]

        metrics.extend(rows)
        probe = read_json(folder / "compile.json") if "compile.json" in worker["files"] else None

        if "shard" in worker and manifest.get("compile_compiler"):
            symbols = {row["symbol"] for row in assigned[DEFAULT]["cases"]}
            shards.verify_probes(probe, symbols, manifest["compile_repetitions"])

        if probe:
            probes.append(probe)

        if "shard" in worker:
            workers.append({"number": worker["shard"], "host": worker["host"], "started": worker["started"],
                            "counters": worker["configuration"]["counters"],
                            "completed": worker["completed"], "cases": len(rows), "timing": diagnostics})

    if workers:
        host = dict(workers[0]["host"])
        manifest["host"] = host
        manifest["started"] = min(worker["started"] for worker in workers)
        manifest["completed"] = max(worker["completed"] for worker in workers)
        manifest["workers"] = workers
        manifest["configuration"]["counters"] = sorted(set.intersection(*(set(w["counters"]) for w in workers)))
        models = {cpu_label(worker["host"]) for worker in workers}

        if len(models) > 1:
            host["cpu_model"] = f"{len(models)} CPU models"
            host.pop("guest_host", None)

        host["shard_count"] = len(workers)
        positions = {row["workload"]: index for index, row in enumerate(registration[DEFAULT]["cases"])}
        metrics.sort(key=lambda row: positions[row["workload"]])

    return metrics, timing, reference, shards.merge_probes(probes)


def load_run(directory):
    manifest = read_json(directory / "manifest.json")
    check_files(directory, manifest)
    registration = read_json(directory / "registration.json")
    metrics, timing, reference, probes = read_measurements(directory, manifest, registration)
    inputs = checked_inputs(read_json(directory / "input-audit.json"), metrics)

    for item in read_json(directory / "corpus.json")["datasets"]:
        if "domains" in item and item["profile"] in inputs:
            inputs[item["profile"]]["domains"] = item["domains"]

    name = build_name(manifest)
    groups = defaultdict(lambda: defaultdict(dict))

    for row in metrics:
        if "placement" in manifest:
            inputs[row["workload"]]["shard"] = manifest["placement"][row["symbol"]]

        groups[row["precision"], row["case_id"], row["profile"]][row["variant"]][row["measurement"]] = row

    for source in registration[DEFAULT]["cases"]:
        if "source_symbol" in source:
            provider = groups[source["precision"], source["case_id"], source["profile"]][source["variant"]]
            provider[source["measurement"]]["source_symbol"] = source["source_symbol"]

    builds = read_json(directory / "build.json")
    kernels = {}
    instructions = defaultdict(set)
    imports = defaultdict(set)

    for mode in builds["binaries"]:
        audit = read_json(directory / mode / "kernel-audit.json")

        for kernel in audit["kernels"]:
            symbol = kernel["symbol"].partition("::measure_")[2].partition("(")[0]
            instructions[symbol].update(kernel.get("math_instruction_sites", {}))
            imports[symbol].update(kernel.get("import_loads", {}))
            targets = kernels.setdefault(symbol, [])

            for site in kernel["calls_and_tail_jumps"]:
                target = site["target"]

                if not target.startswith(f"ccm::bench::standard::measure_{symbol}(") and target not in targets:
                    targets.append(target)

    for providers in groups.values():
        for key in (DEFAULT, "platform", "ccmath_generic", "ccmath_deterministic", "ccmath_simd", "ccmath_no_simd"):
            for mode, row in providers.get(key, {}).items():
                symbol = row["case_id"] + "_" + key + ("_latency" if mode == "latency" else "")
                row["targets"] = kernels.get(symbol)
                row["instructions"] = sorted(instructions[symbol])

                if imports[symbol]:
                    row["imports"] = sorted(imports[symbol])

    return {"name": name, "manifest": manifest, "binaries": builds["binaries"], "groups": groups,
            "libraries": library_info(builds, manifest, registration), "timing": timing, "inputs": inputs,
            "c_compiler": builds["settings"].get("CCMATH_BENCH_LIBM_C_COMPILER_VERSION"),
            "kernels": kernels, "imports": {name: sorted(slots) for name, slots in imports.items() if slots},
            "rows": len(metrics), "reference": reference, "compile": probes}


def cpu_label(host):
    label = host["guest_host"] + " (guest)" if host.get("guest_host") else host["cpu_model"]

    return f"{host['shard_count']} runners / {label}" if "shard_count" in host else label


def check_runs(runs, workflow=None):
    first = runs[0]["manifest"]
    identities = set()

    for run in runs:
        manifest = run["manifest"]

        if any(manifest[field] != first[field] for field in ("version", "commit", "workflow", "attempt", "dirty")):
            raise ValueError("Cannot combine different revisions or attempts")

        if workflow and (manifest["workflow"], manifest["attempt"], manifest["commit"], manifest["dirty"]) != workflow:
            raise ValueError("Evidence does not match this workflow")

        if first["dirty"]:
            left, right = first["sources"], manifest["sources"]

            if (left["tracked_changes"]["sha256"] != right["tracked_changes"]["sha256"]
                    or left["untracked_sources"] != right["untracked_sources"]):
                raise ValueError("Cannot combine runs with different local source changes")

        identity = run["name"], cpu_label(manifest["host"])

        if identity in identities:
            raise ValueError(f"Duplicate benchmark run for {identity}")

        identities.add(identity)


def display_rows(run):
    for (precision, case, profile), providers in run["groups"].items():
        first = providers[DEFAULT]["throughput"]

        if canonical(first):
            name = first["symbol"].removeprefix("ccm::")

            if case.startswith("hypot3"):
                name = "hypot (3D)"
            elif case in ("nanf", "nanl"):
                name = "nan"

            yield precision, name, profile, providers


def standard_call(row):
    expression = row.get("source_expression", "")

    if row["family"] == "application":
        names = dict.fromkeys("std::" + part.partition("(")[0] for part in expression.split("std::")[1:])

        return ", ".join(names) or "Arithmetic"

    return expression.removeprefix("r0 = ").removesuffix(";")


def standard_label(standard_library):
    return standard_library.partition(" (")[0] if standard_library else PROVIDERS["platform"]


def target_label(symbol):
    if symbol.startswith("?"):
        name, _, scope = symbol.removeprefix("??$").removeprefix("?").partition("@")

        if name.isidentifier() and "@@" in scope:
            return name

    if symbol.startswith("_ZN3ccm"):
        rest = symbol.removeprefix("_ZN3ccm")

        while rest and rest[0] in "0123456789":
            token = rest.lstrip("0123456789")
            digits = len(rest) - len(token)

            if digits > len(str(len(token))):
                break

            length = int(rest[:digits])
            name, rest = token[:length], token[length:]

            if not name.isidentifier():
                break

            if rest.startswith(("I", "E")):
                return name

    return symbol


def speed_direction(speed):
    _, low, high = speed

    if speed_tenths(low) > 0:
        return "faster"

    if speed_tenths(high) < 0:
        return "slower"

    return ""


def worker_summary(worker):
    host = worker["host"]
    controls = host.get("stability", {})
    power = host.get("frequency_governor")

    if controls.get("power_scheme"):
        power = controls["power_scheme"].partition("(")[2].rstrip(")") or controls["power_scheme"]

    priority = "Above normal" if controls.get("process_options", {}).get("creationflags") else None

    if "nice" in controls:
        priority = f"nice {controls['nice']}"

    return {"number": worker["number"], "cpu": cpu_label(host), "core": host["selected_cpu"],
            "os": host.get("os_version") or host["kernel"], "load": controls.get("before_percent"),
            "quiet": controls.get("quiet"), "power": power, "priority": priority, "cases": worker["cases"],
            "timing": worker["timing"], "image": host.get("runner_image")}


def snapshot(run):
    manifest = run["manifest"]
    host = manifest["host"]
    series = {}
    families = {}
    samples = {}

    for precision, name, profile, providers in display_rows(run):
        if profile not in PROFILES:
            continue

        family = providers[DEFAULT]["throughput"]["family"]
        families[name] = family

        if family == "application" and profile == "ordinary":
            profile = "application"

        audit = run["inputs"][providers[DEFAULT]["throughput"]["workload"]]
        sample = {key: audit[key] for key in ("case", "count", "distinct", "focus", "shard") if key in audit}
        samples.setdefault(precision, {}).setdefault(profile, {})[name] = sample
        values = {}

        for provider in PROVIDERS:
            if provider not in providers:
                continue

            measurements = providers[provider]
            fields = {}

            for mode, row in measurements.items():
                fields[mode] = [float(f"{x:.6g}") for x in row["ns"]] + [round(x, 9) for x in row["speedup"]]
                direction = speed_direction(row["speedup"])

                if direction:
                    fields.setdefault("direction", {})[mode] = direction

                if "input_change" in row:
                    fields.setdefault("inputChange", {})[mode] = row["input_change"]

                if "cycles" in row["counters"]:
                    fields[mode].append(float(f"{row['counters']['cycles']:.6g}"))

                accuracy = row["accuracy"]

                if accuracy and (mode == "throughput" or "different_outputs" in accuracy):
                    record = [accuracy[k] for k in ("p99_ulp", "max_ulp", "nonfinite_class_mismatches",
                                                     "signed_zero_mismatches", "class")]

                    if "different_outputs" in accuracy:
                        record.append(accuracy["different_outputs"])

                    fields["accuracy" if mode == "throughput" else "latencyAccuracy"] = record

            if provider == "platform":
                fields["call"] = standard_call(measurements["throughput"])

            if provider in (DEFAULT, "platform"):
                fields["linked"] = {}

                for mode, row in measurements.items():
                    targets = row["targets"]
                    calls = [target_label(t) for t in targets] if targets is not None else None
                    fields["linked"][mode] = {"calls": calls, "instructions": row["instructions"]}

                    if "imports" in row:
                        fields["linked"][mode]["imports"] = row["imports"]

            values[provider] = fields

        series.setdefault(precision, {}).setdefault(profile, {})[name] = values

    controls = {typ: providers[DEFAULT]["latency"] for (typ, _, _), providers in run["groups"].items()
                if providers[DEFAULT]["throughput"]["family"] == "control"}

    return {"name": run["name"], "cpu": cpu_label(host), "date": manifest["started"][:10],
            "workers": [worker_summary(worker) for worker in manifest.get("workers", [])],
            "identity": {typ: row["ns"][0] for typ, row in controls.items()},
            "identityCycles": {typ: row["counters"]["cycles"] for typ, row in controls.items() if "cycles" in row["counters"]},
            "commit": manifest["commit"], "dirty": manifest["dirty"], "runner": manifest["runner"],
            "workflow": manifest["workflow"], "runtime": manifest["runtime_library"], "flags": manifest["flags"],
            "standardLibrary": manifest.get("standard_library"), "libraries": run.get("libraries", {}), "timing": run.get("timing"),
            "longDoubleBits": manifest["long_double"]["mant_dig"], "blocks": manifest["configuration"]["blocks"],
            "simd": manifest.get("simd"),
            "families": families, "series": series, "samples": samples}


def front_page(runs):
    return {"version": VERSION, "providers": PROVIDERS, "order": list(PROVIDERS), "palette": PALETTE,
            "baselines": {key: baseline_for(key) for key in PROVIDERS},
            "types": TYPES, "featured": FEATURED, "families": FAMILIES,
            "profiles": PROFILES, "runs": [snapshot(run) for run in runs]}


def preview_rows(view):
    first = view["runs"][0]
    cases = first["series"]["f64"]["ordinary"]
    names = [name for name in PREVIEW if name in cases]

    if not names:
        raise ValueError("The front page needs a featured double-precision function")

    columns = [key for key in COMPARISONS if any(key in cases[name] for name in names)]
    native = next((key for key in ("glibc_libm", "core_math", "openlibm", "llvm_libc") if any(key in cases[name] for name in names)), None)

    if native:
        columns.extend([POINTER, native])

    return names, columns, cases


def scale_ticks(maximum):
    order = 10 ** math.floor(math.log10(maximum / 4))
    step = next(unit * order for unit in (1, 1.25, 1.5, 2, 2.5, 3, 4, 5, 6, 8, 10) if unit * order * 4 >= maximum)

    return [i * step for i in range(5)]


def preview_figure(view):
    from matplotlib.figure import Figure
    from matplotlib.lines import Line2D
    from matplotlib.patches import FancyBboxPatch, Rectangle
    from matplotlib.transforms import Affine2D

    from svg_tooltip import SVGTooltip

    ink, muted = "#16273f", "#435974"
    hatches = {"solid": "", "up": "///", "down": "\\" * 3, "dot": ".", "horizontal": "--", "vertical": "||", "cross": "xxx"}

    names, columns, cases = preview_rows(view)
    standard = standard_label(view["runs"][0].get("standardLibrary"))
    libraries = {key: standard if key == "platform" else PROVIDERS[key] for key in columns}
    stride = 188 + 26 * len(columns)
    width, height = 1080, 2 * stride + 112
    pitch = 854 // len(names)
    cell = pitch - 9
    span = cell - 39
    step = min(23, (span - 4) / len(columns))

    fig = Figure(figsize=(width / 72, height / 72), dpi=72, frameon=False)
    coords = Affine2D().scale(1 / width, -1 / height).translate(0, 1) + fig.transFigure
    fig.add_artist(FancyBboxPatch((0, 0), width, height, boxstyle="round,pad=0,rounding_size=10",
                                  facecolor="white", linewidth=0, zorder=-1, transform=coords))

    def text(x, y, label, size, color=ink, align="left", bold=False):
        fig.text(x, y, label, transform=coords, fontsize=size, color=color, ha=align,
                 va="baseline", weight="bold" if bold else "normal")

    def box(x, y, w, h, **style):
        fig.add_artist(Rectangle((x, y), w, h, transform=coords, linewidth=0, **style))

    def paint(key):
        color, _, pattern = PALETTE[key]
        return dict(facecolor=color, edgecolor="white", hatch=hatches[pattern])

    text(16, 29, "Median ns/call", 17, bold=True)
    text(170, 29, "Lower is faster", 16, muted)
    text(366, 29, "Speed change", 17, bold=True)

    for x, direction in ((520, "faster"), (615, "slower")):
        text(x, 29, MARKS[direction] + " " + direction, 16, INKS[direction], bold=True)

    text(1060, 29, "Whiskers show 95% intervals.", 16, muted, "right")
    box(16, 44, 1044, 1, facecolor="#c8d5e4")

    warnings = False
    for panel, (mode, heading) in enumerate(zip(MODES, ("Batch time", "Scalar latency"), strict=True)):
        top = 54 + panel * stride
        text(16, top + 83, heading, 21, bold=True)

        for j, key in enumerate(columns):
            y = top + 173 + 26 * j
            box(16, y - 13, 17, 14, **paint(key))
            text(40, y, libraries[key], 14, bold=True)
            fig.add_artist(Line2D([16, 1060], [y + 8, y + 8], transform=coords,
                                  linewidth=1, color="#d8e2ee", solid_capstyle="butt"))

        for i, name in enumerate(names):
            left = 214 + pitch * i
            values = cases[name]
            ticks = scale_ticks(max(max(values[k][mode][:3]) for k in columns if k in values))
            text(left + cell / 2, top + 21, name, 17, align="center", bold=True)

            ax = fig.add_axes([(left + 39) / width, 1 - (top + 143) / height, span / width, 104 / height])
            ax.set(xlim=(0, span), ylim=(0, ticks[-1]), xticks=[])
            ax.set_yticks(ticks, [f"{tick:g}" for tick in ticks], va="baseline")
            ax.tick_params(axis="y", length=0, pad=5, labelsize=13, colors=muted)

            for label in ax.get_yticklabels():
                label.set_transform(label.get_transform() + Affine2D().translate(0, -4))

            ax.spines[["right", "top"]].set_visible(False)
            ax.spines["left"].set_color("#acbfd3")
            ax.spines["bottom"].set_color("#667991")
            ax.set_axisbelow(True)
            ax.grid(axis="y", color="#c8d5e4", linewidth=1)

            for j, key in enumerate(columns):
                if key not in values:
                    continue

                row = values[key]
                value, low, high, ratio = row[mode][:4]
                x = span / 2 + step * (j + 0.5 - len(columns) / 2)
                bars = ax.bar(x, value, width=step - 2, linewidth=0, **paint(key),
                              yerr=[[value - low], [high - value]], ecolor=ink, capsize=3,
                              error_kw={"elinewidth": 1.5, "capthick": 1.5})

                delta = speed_change(ratio) if key != baseline_for(key) else ""
                title = f"{name} / {libraries[key]} / {value:g} ns" + (f" / {delta}" if delta else "")
                bars[0].set_path_effects([SVGTooltip(title)])
                mark = f"{mode}-{name}-{key}"
                bars[0].set_gid("bar-" + mark)
                bars.errorbar.lines[2][0].set_gid("interval-" + mark)

                y = top + 173 + 26 * j
                direction = row.get("direction", {}).get(mode)
                if direction:
                    box(left, y - 16, cell, 23, facecolor=TINTS[direction])

                quality = row.get("latencyAccuracy") if mode == "latency" else None
                quality = quality or row.get("accuracy")
                if quality and quality[4] in WARNINGS:
                    warnings = True
                    text(left + 3, y, "!", 15, INKS["warning"], bold=True)

                middle = left + cell // 2
                if not delta:
                    text(middle, y, f"{value:.3g}", 14, align="center")
                else:
                    text(middle - 3, y, f"{value:.3g}", 14, align="right")
                    text(middle + 3, y, delta, 13, INKS.get(direction, muted), bold=bool(direction))

    native = next((libraries[key] for key in columns if key in MATH_LIBRARIES), None)
    if native:
        reference = (f"We compare {native} and CCMath using indirect calls in the same loop. "
                     "Other speed changes are relative to CCMath default.")
    else:
        reference = "Speed changes are relative to CCMath default."

    text(16, height - 64, reference, 15, muted)
    text(16, height - 41, "Shading marks speed changes whose 95% interval excludes 0%.", 15, muted)

    if warnings:
        text(16, height - 18, "!  Sampled error above 1 ULP or a disagreement. See the function page for accuracy details.",
             15, INKS["warning"])

    return fig


def preview(path, view):
    from matplotlib import rc_context

    path.parent.mkdir(parents=True, exist_ok=True)
    with rc_context({"font.family": "sans-serif", "font.sans-serif": ["Arial", "Liberation Sans", "DejaVu Sans"],
                     "svg.fonttype": "none", "svg.hashsalt": "ccmath", "axes.linewidth": 1, "hatch.linewidth": 1.25}):
        fig = preview_figure(view)
        fig.savefig(path, format="svg", metadata={
            "Title": "CCMath double-precision timings on common inputs",
            "Description": "Median ns/call for independent and dependent calls, with 95% bootstrap intervals.",
            "Date": None,
        })


def history_point(run):
    manifest = run["manifest"]
    settings = {key: manifest[key] for key in ("version", "compiler", "runtime_library", "flags", "configuration",
                                                 "runner", "corpus_sha256", "google_benchmark")}
    settings["standard_library"] = manifest.get("standard_library")
    settings["host"] = {key: manifest["host"].get(key) for key in ("system", "machine", "target_arch", "rosetta", "cpu_model", "os_version", "kernel",
                                                                   "guest_host", "virtualization")}

    if "workers" in manifest:
        settings["placement"] = manifest["placement"]
        settings["workers"] = [{k: summary[k] for k in ("cpu", "os", "priority", "power")} for summary in
                               map(worker_summary, manifest["workers"])]

    digest = sha256(json.dumps(settings, sort_keys=True).encode()).hexdigest()
    series = {name: {mode: providers[DEFAULT][mode]["ns"] for mode in MODES}
              for precision, name, profile, providers in display_rows(run)
              if precision == "f64" and name in FEATURED and profile == "ordinary"}

    return {"identity": digest, "name": run["name"], "date": manifest["started"], "commit": manifest["commit"],
            "workflow": manifest["workflow"], "dirty": manifest["dirty"], "series": series}


def history_for(runs, previous):
    history = read_json(previous) if previous else {"version": VERSION, "points": []}

    if history["version"] != VERSION:
        raise ValueError("Incompatible benchmark history")

    for run in runs:
        point = history_point(run)
        points = history["points"]
        points[:] = [p for p in points if (p["identity"], p["date"]) != (point["identity"], point["date"])]
        points.append(point)
        run["history"] = [p for p in points if p["identity"] == point["identity"] and p["dirty"] == point["dirty"]][-12:]

    history["points"] = sorted(history["points"], key=lambda p: p["date"])[-364:]

    return history


def generate(directories, output, summary=None, previous=None, history=None, chart=None):
    from pdf_report import render

    runs = [load_run(path) for path in directories]
    workflow = None

    if "GITHUB_RUN_ID" in os.environ:
        workflow = (os.environ["GITHUB_RUN_ID"], os.environ["GITHUB_RUN_ATTEMPT"], os.environ["GITHUB_SHA"], False)

    check_runs(runs, workflow)
    runs.sort(key=lambda r: ("guest_host" in r["manifest"]["host"], "linux x64" not in r["name"].lower(), r["name"]))
    points = history_for(runs, previous)
    view = front_page(runs)
    output.parent.mkdir(exist_ok=True, parents=True)
    render(runs, output)

    if summary:
        from explorer import write_observations

        summary.parent.mkdir(exist_ok=True, parents=True)
        summary.write_text(json.dumps(view, allow_nan=False, separators=(",", ":")) + "\n", encoding="utf-8")
        write_observations(summary.with_name("observations.zip"), runs, view)

    if history:
        history.parent.mkdir(exist_ok=True, parents=True)
        environment.write_json(history, points)

    if chart:
        preview(chart, view)

from collections import defaultdict
from hashlib import sha256
import json
import math
import os
from xml.etree import ElementTree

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
    POINTER: "CCMath via pointer", "glibc_libm": "GNU libm", "llvm_libc": "LLVM libm", "arm_libm": "Arm Optimized Routines",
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


def preview(path, view):
    names, columns, cases = preview_rows(view)
    standard = standard_label(view["runs"][0].get("standardLibrary"))
    stride = 188 + 26 * len(columns)
    height = 2 * stride + 64
    svg = ElementTree.Element("svg", xmlns="http://www.w3.org/2000/svg", viewBox=f"0 0 1080 {height}", width="1080", height=str(height),
                              fill="#16273f", attrib={"font-family": "system-ui, sans-serif", "font-size": "17"})
    add = ElementTree.SubElement
    add(svg, "title").text = "CCMath double-precision timings on common inputs"
    add(svg, "desc").text = "Median ns/call for independent and dependent calls, with 95% bootstrap intervals."
    add(svg, "rect", width="1080", height=str(height), rx="10", fill="white")
    defs = add(svg, "defs")
    hatches = {"up": "M0 7L7 0", "down": "M0 0L7 7", "horizontal": "M0 3.5H7", "vertical": "M3.5 0V7",
               "cross": "M0 0L7 7M0 7L7 0"}
    for key in columns:
        color, _, pattern = PALETTE[key]
        paint = add(defs, "pattern", id=key, width="7", height="7", patternUnits="userSpaceOnUse")
        add(paint, "rect", width="7", height="7", fill=color)
        if pattern == "dot":
            add(paint, "circle", cx="3.5", cy="3.5", r="1.4", fill="white")
        elif pattern != "solid":
            add(paint, "path", d=hatches[pattern], stroke="white", attrib={"stroke-width": "1.4"})

    step_x = 854 // len(names)
    warnings = False
    for panel, (mode, label) in enumerate(zip(MODES, ("Batch time", "Scalar latency"))):
        top = 18 + panel * stride
        add(svg, "text", x="16", y=str(top + 28), attrib={"font-weight": "bold", "font-size": "21"}).text = label
        for j, note in enumerate(("Lower is faster", "Median ns/call", "with speed change")):
            add(svg, "text", x="16", y=str(top + 61 + 22 * j), fill="#435974", attrib={"font-size": "15"}).text = note

        for j, key in enumerate(columns):
            baseline = top + 173 + j * 26
            library = standard if key == "platform" else PROVIDERS[key]
            add(svg, "rect", x="16", y=str(baseline - 13), width="17", height="14", fill=f"url(#{key})")
            add(svg, "text", x="40", y=str(baseline), attrib={"font-size": "14", "font-weight": "bold"}).text = library
            add(svg, "path", d=f"M16 {baseline + 8}H1060", stroke="#d8e2ee")

        for i, name in enumerate(names):
            left = 214 + i * step_x
            width = step_x - 9
            values = cases[name]
            highest = max(max(values[k][mode][:3]) for k in columns if k in values)
            ticks = scale_ticks(highest)
            ceiling = ticks[-1]
            axis = left + 39
            right = left + width
            add(svg, "text", x=str(left), y=str(top + 21), attrib={"font-weight": "bold"}).text = name
            add(svg, "text", x=str(right), y=str(top + 21), fill="#435974",
                attrib={"text-anchor": "end", "font-size": "12"}).text = "ns/call"
            for mark, tick in enumerate(ticks):
                y = top + 143 - mark * 26
                add(svg, "text", x=str(axis - 5), y=str(y + 4), fill="#435974",
                    attrib={"text-anchor": "end", "font-size": "13"}).text = f"{tick:g}"
                add(svg, "path", d=f"M{axis-2} {y}H{right}", stroke="#c8d5e4" if mark else "#667991")

            add(svg, "path", d=f"M{axis} {top+39}v104", stroke="#acbfd3")
            step = min(23, (right - axis - 4) / len(columns))
            for j, key in enumerate(columns):
                if key not in values:
                    continue

                x = (axis + right) / 2 + step * (j + 0.5 - len(columns) / 2)
                value, low, high = values[key][mode][:3]
                bar_height = value * 104 / ceiling
                rect = add(svg, "rect", x=f"{x-step/2+1:.2f}", y=f"{top+143-bar_height:.2f}",
                           width=f"{step-2:.2f}", height=f"{bar_height:.2f}", fill=f"url(#{key})")
                library = standard if key == "platform" else PROVIDERS[key]
                delta = speed_change(values[key][mode][3]) if key != baseline_for(key) else ""
                add(rect, "title").text = f"{name} / {library} / {value:g} ns" + (f" / {delta}" if delta else "")
                a, b = (top + 143 - v * 104 / ceiling for v in (low, high))
                add(svg, "path", d=f"M{x-3:.2f} {a:.2f}h6m-3 0V{b:.2f}m-3 0h6", stroke="#16273f", fill="none",
                    attrib={"stroke-width": "1.5"})

                direction = values[key].get("direction", {}).get(mode)
                y = top + 173 + j * 26
                tone = INKS.get(direction, "#435974")
                numeric = f"{value:.3g}"
                if direction:
                    add(svg, "rect", x=str(left), y=str(y - 16), width=str(width), height="23", fill=TINTS[direction])

                quality = values[key].get("latencyAccuracy") if mode == "latency" else None
                quality = quality or values[key].get("accuracy")
                if quality and quality[4] in WARNINGS:
                    warnings = True
                    add(svg, "text", x=str(left + 3), y=str(y), fill=INKS["warning"],
                        attrib={"font-weight": "bold", "font-size": "15"}).text = "!"

                middle = left + width // 2
                add(svg, "text", x=str(middle - 3 if delta else middle), y=str(y),
                    attrib={"text-anchor": "end" if delta else "middle", "font-size": "14"}).text = numeric
                if delta:
                    add(svg, "text", x=str(middle + 3), y=str(y), fill=tone,
                        attrib={"font-weight": "bold" if direction else "normal", "font-size": "13"}).text = delta

    if warnings:
        add(svg, "text", x="16", y=str(height - 43), fill=INKS["warning"], attrib={"font-size": "15"}).text = (
            "!  Sampled error above 1 ULP or a disagreement. See the function page for accuracy details.")

    footer = str(height - 18)
    add(svg, "text", x="16", y=footer, fill="#435974", attrib={"font-size": "15"}).text = "Whiskers show 95% intervals."
    for x, direction in (("278", "faster"), ("370", "slower")):
        add(svg, "text", x=x, y=footer, fill=INKS[direction], attrib={"font-weight": "bold"}).text = MARKS[direction] + " " + direction

    reference = "vs CCMath with the same call path" if POINTER in columns else "vs CCMath default"
    add(svg, "text", x="465", y=footer, fill="#435974", attrib={"font-size": "15"}).text = (
        reference + ". Shading requires a 95% interval excluding 0%.")
    path.parent.mkdir(parents=True, exist_ok=True)
    ElementTree.indent(svg)
    ElementTree.ElementTree(svg).write(path, encoding="utf-8")


def update_readme(path, view):
    original = path.read_text(encoding="utf-8")
    before, start, rest = original.partition("## Benchmarks\n")
    _, end, after = rest.partition("## Accuracy and conformance\n")
    if not start or not end:
        raise ValueError("Could not find the benchmark section in the README")

    first = view["runs"][0]
    names, columns, cases = preview_rows(view)
    standard = first.get("standardLibrary") or PROVIDERS["platform"]
    labels = [standard if key == "platform" else PROVIDERS[key] for key in columns]
    measured = [PROVIDERS[key] for key in MATH_LIBRARIES if any(key in run.get("libraries", {}) for run in view["runs"])]
    caption = f"Median time per call over {first['blocks']} paired runs with common double-precision inputs."
    if measured:
        peers = ", ".join(measured[:-1]) + " and " + measured[-1] if len(measured) > 1 else measured[0]
        caption += f" The full report includes {peers}."

    comparison = "Speed change compares direct calls with CCMath default."
    if POINTER in columns:
        comparison += f" {PROVIDERS[columns[-1]]} and its CCMath baseline use the same function pointer loop."

    lines = [
        "[Benchmark explorer](https://ccmath.readthedocs.io/en/latest/benchmarks.html) | "
        "[Full report (PDF)](benchmarks/reports/ccmath-benchmarks.pdf) | [Methodology](benchmarks)",
        "",
        caption,
        "",
        "[![Throughput and latency by function and library](benchmarks/reports/comparison.svg)]"
        "(https://ccmath.readthedocs.io/en/latest/#benchmarks)",
        "",
        "<details>",
        "<summary>Batch time and latency in ns/call</summary>",
        "",
        comparison + " +25% means 1.25× as fast. −50% means half as fast.",
        "",
        "| Function | Measurement | " + " | ".join(labels) + " |",
        "|---|---|" + "---:|" * len(columns),
    ]
    for name in names:
        for mode, label in zip(MODES, ("Batch", "Latency")):
            cells = []
            for key in columns:
                entry = cases[name].get(key)
                if not entry:
                    cells.append("N/A")
                    continue

                timing = entry[mode]
                value = f"{timing[0]:.3g}"
                if key != baseline_for(key):
                    delta = speed_change(timing[3])
                    value += f" ({delta})"

                cells.append(value)

            lines.append(f"| {name} | {label} | " + " | ".join(cells) + " |")

    revision = first["commit"][:12] + (" with local changes" if first["dirty"] else "")
    lines.extend(["", "</details>", "", f"{first['cpu']} / {first['name']} / {first['runtime']} / {first['date']} / {revision}", ""])
    path.write_text(before + start + "\n" + "\n".join(lines) + "\n" + end + after, encoding="utf-8")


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


def generate(directories, output, summary=None, previous=None, history=None, readme=None, chart=None):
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

    if chart or readme:
        preview(chart or output.with_name("comparison.svg"), view)

    if readme:
        update_readme(readme, view)

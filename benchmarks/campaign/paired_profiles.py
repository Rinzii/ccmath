import argparse
import csv
import hashlib
import itertools
import json
from pathlib import Path
import random
import subprocess
from tempfile import TemporaryDirectory

import numpy as np

import environment
import function_inputs
import native_evidence
import pow_inputs
from registry import CCMATH_PATH_ARITIES


TARGETS = {"arm64": ("aarch64", "arm"), "x64": ("x86_64", "amd")}
REQUIRED_PEERS = ("glibc_libm", "llvm_libc")
DATASETS = pow_inputs.DATASETS
BLOCKS = DATASETS * 24
MINIMUM_CALLS = 262144
BOOTSTRAP_SAMPLES = 10000
MIXES = (("mix", "Common mix"), ("rare", "2% alternate"), ("grouped", "Grouped control"), ("shuffled", "Shuffled control"))


def selected_functions(registration):
    variants = {}
    seen = set()

    for row in json.loads(registration.read_bytes())["cases"]:
        operation = row["symbol"].removeprefix("ccm::")
        arity = CCMATH_PATH_ARITIES.get(operation, len(row["input_types"]))

        if row["precision"] == "f64" and row["input_types"] == ["f64"] * arity and row["output_types"] == ["f64"]:
            key = row["workload"], row["variant"]

            if key in seen:
                raise ValueError(f"Duplicate binary64 provider {key}")

            seen.add(key)
            variants.setdefault(operation, set()).add(row["variant"])

    functions = {name: providers for name, providers in sorted(variants.items()) if "ccmath_generic" in providers}
    missing = functions.keys() - function_inputs.WORKLOADS.keys() - {"pow"}

    if missing:
        raise ValueError(f"Missing paired workloads for {sorted(missing)}")

    return functions


def registered_vendor(architecture, operation, providers):
    vendor = TARGETS[architecture][1]
    required = {"ccmath_generic", *REQUIRED_PEERS}

    if operation == "pow":
        required.add(f"{vendor}_libm")

    missing = required - providers

    if missing:
        raise ValueError(f"Missing binary64 providers for {operation}: {sorted(missing)}")

    return vendor if f"{vendor}_libm" in providers else "none"


def kernel_order(vendor):
    kernels = ("ccmath", *REQUIRED_PEERS)

    return kernels if vendor == "none" else (*kernels, vendor)


def check_owners(owners):
    if (set(owners) != set(REQUIRED_PEERS) or len(set(owners.values())) != len(REQUIRED_PEERS)
            or not all(Path(path).is_absolute() for path in owners.values())):
        raise ValueError("Expected distinct absolute provider paths for glibc_libm and llvm_libc")


def profile_names(operation, selection):
    if operation == "pow":
        return pow_inputs.PROFILES[selection]

    common, hard = function_inputs.WORKLOADS[operation]
    common = tuple(key for key, _ in MIXES + common)
    hard = ("difficult", *(key for key, _ in hard))

    return {"common": common, "hard": hard, "all": common + hard}[selection]


def corpora(operation, selection):
    if operation == "pow":
        yield from pow_inputs.corpora(selection)

        return

    inputs = function_inputs.workloads(operation)
    common, hard = function_inputs.WORKLOADS[operation]

    if selection != "common":
        for name, _ in hard:
            yield name, inputs[name]

        yield "difficult", np.concatenate([inputs[name] for name, _ in hard])

    if selection == "hard":
        return

    for name, _ in common:
        yield name, inputs[name]

    groups = [inputs[name] for name, _ in common]
    yield "mix", np.concatenate(groups)

    rng = np.random.default_rng(0x51B3DE)

    for index in range(DATASETS):
        for tag, sizes in (("rare", (19600, 200, 200)), ("control", (10000, 5000, 5000))):
            draws = [group[rng.integers(len(group), size=count)] for group, count in zip(groups[:3], sizes, strict=True)]
            yield f"{tag}{index}", np.concatenate(draws)


def schedule(operation, profiles, kernel_count):
    if operation == "pow":
        names = [name for name in pow_inputs.SCHEDULE_ORDER if name in profiles]
        varied = {"control", "generic", "rare", "ordinary"}
    else:
        names = list(profiles)
        varied = {"control", "rare"}

    rng = random.Random(0x51B3DE)
    permutations = list(itertools.permutations(range(kernel_count)))
    orders = {(name, dataset): rng.sample(permutations, len(permutations))
              for name in names for dataset in range(DATASETS)}

    for block in range(BLOCKS):
        cycle, slot = divmod(block, DATASETS)

        if slot == 0:
            datasets = rng.sample(range(DATASETS), DATASETS)

        dataset = datasets[slot]

        if block % len(names) == 0:
            shuffled = rng.sample(names, len(names))
            offsets = rng.sample(range(len(names)), len(names))

        start = offsets[block % len(names)]
        cases = []

        for name in shuffled[start:] + shuffled[:start]:
            tag = "control" if name in ("grouped", "shuffled") else name
            file = tag + str(dataset) if tag in varied else tag
            order = orders[name, dataset][cycle % len(permutations)]
            cases.append((name, file, rng.getrandbits(31), *order))

        yield dataset, cases


def encode_schedule(plan):
    return "".join(" ".join(map(str, (block, dataset, *itertools.chain.from_iterable(cases)))) + "\n"
                   for block, (dataset, cases) in enumerate(plan))


def read_rows(path):
    with path.open(newline="") as stream:
        return list(csv.DictReader(stream))


def checksums(path, counts, kernels):
    rows = read_rows(path)
    checks = {(row["file"], row["kernel"]): int(row["checksum"]) for row in rows}

    if len(checks) != len(rows) or set(checks) != set(itertools.product(counts, kernels)):
        raise ValueError("Unexpected workload checksum inventory")

    for row in rows:
        if int(row["count"]) != counts[row["file"]]:
            raise ValueError(f"Incorrect input count for {row['file']}")

    return checks


def timings(output, plan, counts, kernels, profiles):
    checks = checksums(output / "check.csv", counts, kernels)
    samples = {name: np.empty((BLOCKS, len(kernels))) for name in profiles}
    streams = {name: set() for name in profiles}

    for block, (_, cases) in enumerate(plan):
        rows = read_rows(output / "raw" / f"{block:02d}.csv")

        if len(rows) != len(cases) * len(kernels):
            raise ValueError(f"Incomplete workload round {block}")

        hashes = {}

        for index, (name, file, _, *order) in enumerate(cases):
            count = counts[file]
            repeats = (MINIMUM_CALLS + count - 1) // count
            calls = repeats * count

            for position, kernel in enumerate(order):
                row = rows[index * len(kernels) + position]
                actual = (int(row["block"]), row["profile"], row["file"], int(row["position"]), row["kernel"])

                if actual != (block, name, file, position, kernels[kernel]):
                    raise ValueError(f"Unexpected workload order in round {block} for {name}")

                elapsed = int(row["elapsed_ns"])

                if int(row["calls"]) != calls or int(row["repeats"]) != repeats or elapsed <= 0:
                    raise ValueError(f"Invalid workload timing in round {block} for {name}")

                if hashes.setdefault(name, int(row["input_hash"])) != int(row["input_hash"]):
                    raise ValueError(f"Unpaired workload inputs in round {block} for {name}")

                if int(row["output_hash"]) != (checks[file, kernels[kernel]] * repeats) % (1 << 64):
                    raise ValueError(f"Incorrect workload checksum in round {block} for {name}")

                samples[name][block, kernel] = elapsed / calls

            streams[name].add(hashes[name])

        if "grouped" in hashes and hashes["grouped"] == hashes["shuffled"]:
            raise ValueError(f"Identical control order in round {block}")

    if any(len(hashes) != BLOCKS for hashes in streams.values()):
        raise ValueError("Repeated input order across rounds")

    return samples


def interval(point, draws):
    return point, *np.percentile(draws, [2.5, 97.5])


def change(left, right):
    return interval(100 * (left[0] / right[0] - 1), 100 * (left[1] / right[1] - 1))


def summarize(output, samples, kernels):
    draws = np.random.default_rng(513732).integers(0, BLOCKS, (BOOTSTRAP_SAMPLES, BLOCKS))
    estimates = {}

    with (output / "timings.csv").open("x", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(["profile", "kernel", "median_ns", "ci_low_ns", "ci_high_ns", "ccmath_vs_kernel_time_pct",
                         "ci_low_pct", "ci_high_pct", "p05_ns", "p95_ns"])

        for profile, values in samples.items():
            for kernel, times in zip(kernels, values.T, strict=True):
                estimate = np.median(times), np.median(times[draws], axis=1)
                estimates[profile, kernel] = estimate
                writer.writerow([profile, kernel, *interval(*estimate), *change(estimates[profile, "ccmath"], estimate),
                                 *np.percentile(times, [5, 95])])

    if "grouped" in samples:
        with (output / "order-effect.csv").open("x", newline="") as stream:
            writer = csv.writer(stream)
            writer.writerow(["kernel", "shuffled_vs_grouped_time_pct", "ci_low_pct", "ci_high_pct"])

            for kernel in kernels:
                writer.writerow([kernel, *change(estimates["shuffled", kernel], estimates["grouped", kernel])])


def collect(binary, output, operation, input_profile, host, providers):
    machine = TARGETS[host["architecture"]][0]
    vendor = registered_vendor(host["architecture"], operation, providers)
    kernels = kernel_order(vendor)
    profiles = profile_names(operation, input_profile)
    plan = list(schedule(operation, profiles, len(kernels)))
    output.mkdir(parents=True, exist_ok=True)

    if any(output.iterdir()):
        raise FileExistsError(output)

    schedule_file = output / "schedule"
    schedule_file.write_text(encode_schedule(plan))
    raw = output / "raw"
    raw.mkdir()

    with TemporaryDirectory() as directory:
        corpus = Path(directory) / "corpus"
        corpus.mkdir()
        counts = {}
        digests = {}

        for name, pairs in corpora(operation, input_profile):
            contents = pairs.astype("<f8", copy=False).tobytes()
            filename = f"{name}.pairs"
            (corpus / filename).write_bytes(contents)
            digests[filename] = hashlib.sha256(contents).hexdigest()
            counts[name] = len(pairs)

        for index in range(-1, BLOCKS):
            path = output / "check.csv" if index < 0 else raw / f"{index:02d}.csv"
            argument = "--check" if index < 0 else str(index)
            log = path.with_suffix(".log")

            with path.open("xb") as stream, log.open("xb") as errors, schedule_file.open("rb") as stdin:
                subprocess.run([binary, operation, argument], cwd=directory, stdin=stdin, stdout=stream, stderr=errors, check=True)

            description = log.read_text()
            fields = description.split()

            if not {f"architecture={machine}", f"vendor={vendor}", f"operation={operation}"}.issubset(fields):
                raise ValueError(f"Unexpected host, function or provider in {log}")

            if f"compiler={host['compiler']} nearest-even gradual-underflow" not in description.lower():
                raise ValueError(f"Unexpected compiler or floating-point environment in {log}")

            paths = {}

            for field in fields:
                key, _, value = field.partition("=")

                if key in REQUIRED_PEERS:
                    if key in paths:
                        raise ValueError(f"Duplicate provider {key} in {log}")

                    paths[key] = value

            check_owners(paths)

            if index == -1:
                owners = paths
            elif paths != owners:
                raise ValueError(f"Changed provider paths in {log}")

    samples = timings(output, plan, counts, kernels, profiles)
    summarize(output, samples, kernels)
    manifest = dict(host, operation=operation, vendor=vendor, kernels=kernels, owners=owners,
                    input_profile=input_profile, profiles=profiles, blocks=BLOCKS,
                    bootstrap_samples=BOOTSTRAP_SAMPLES, minimum_calls=MINIMUM_CALLS, binary_sha256=environment.sha256(binary),
                    corpus_sha256=digests, schedule_sha256=environment.sha256(schedule_file),
                    timings_sha256=environment.sha256(output / "timings.csv"))
    environment.write_json(output / "manifest.json", manifest)


def main():
    parser = argparse.ArgumentParser(description="Measure paired binary64 workloads for the registered generic functions.")
    parser.add_argument("--binary", type=Path, required=True)
    parser.add_argument("--registration", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--compiler", default="clang++")
    parser.add_argument("--input-profile", choices=("all", "common", "hard"), default="all")
    parser.add_argument("--architecture", choices=tuple(TARGETS), required=True)
    args = parser.parse_args()

    operations = selected_functions(args.registration)

    if not operations:
        return

    binary = args.binary.resolve()
    host = native_evidence.host(binary, args.compiler, args.architecture)

    for operation, providers in operations.items():
        print(f"Measuring {operation} on {args.architecture}", flush=True)
        collect(binary, args.output / operation, operation, args.input_profile, host, providers)


if __name__ == "__main__":
    main()

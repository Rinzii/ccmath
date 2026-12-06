import argparse
from collections import defaultdict
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tarfile

from environment import SUITE_TARGETS


MAX_PER_UPLOAD = 999
FILTER_BATCH = 32
ERE_ESCAPES = str.maketrans({c: "\\" + c for c in ".^$*+?(){}|\\"} | {"[": "[[]", "]": "[]]"})


def list_cases(binary, *args):
    return subprocess.check_output([binary, "--benchmark_list_tests=true", *args], text=True).splitlines()


def inventory(directory, suite="all"):
    candidates = sorted(directory.glob("ccm_benchmark_*")) if suite == "all" else [directory / SUITE_TARGETS[suite]]
    owners = {}
    for binary in candidates:
        if not binary.is_file() or not os.access(binary, os.X_OK):
            continue

        names = list_cases(binary)
        if not names:
            raise ValueError(f"{binary} registered no benchmarks")

        for name in names:
            if name in owners:
                raise ValueError(f"Duplicate CodSpeed identity {name} in {owners[name]} and {binary}")
            owners[name] = binary

    if not owners:
        raise ValueError(f"No benchmark registrations in {directory}")

    return owners


def shard_count(count):
    return (count + MAX_PER_UPLOAD - 1) // MAX_PER_UPLOAD


def inventory_digest(owners):
    cases = sorted((name, binary.name) for name, binary in owners.items())
    return hashlib.sha256(json.dumps(cases, separators=(",", ":")).encode()).hexdigest()


def bundle_runtime(directory, binaries, archive, suite="all"):
    corpora = directory.glob("*/corpus") if suite == "all" else [directory / suite / "corpus"]
    members = sorted(set(binaries)) + sorted(corpora) + sorted(directory.glob("libms/*/lib"))
    with tarfile.open(archive, "w") as tar:
        for member in members:
            tar.add(member, arcname=member.relative_to(directory))


def partition(names, shard):
    count = len(names)
    shards = shard_count(count)
    if not 1 <= shard <= shards:
        raise ValueError(f"Invalid shard {shard} of {shards} for {count} registrations")

    return sorted(names)[count * (shard - 1) // shards:count * shard // shards]


def commands(owners, selected):
    grouped = defaultdict(list)
    for name in selected:
        grouped[owners[name]].append(name)

    batches = []
    for binary, names in grouped.items():
        for start in range(0, len(names), FILTER_BATCH):
            batch = names[start:start + FILTER_BATCH]
            pattern = "^(" + "|".join(name.translate(ERE_ESCAPES) for name in batch) + ")$"
            option = "--benchmark_filter=" + pattern
            actual = list_cases(binary, option)
            if sorted(actual) != sorted(batch):
                raise ValueError(f"{binary}: filter selected unexpected registrations for {batch[0]}")
            batches.append([binary, option])

    return batches


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("directory", type=Path)
    parser.add_argument("--suite", choices=(*SUITE_TARGETS, "all"), default="all")
    modes = parser.add_subparsers(dest="mode", required=True)
    plan = modes.add_parser("plan")
    plan.add_argument("--archive", type=Path, help="Write a runtime archive when multiple shards need the build")
    run = modes.add_parser("run")
    run.add_argument("shard", type=int)
    run.add_argument("digest")
    run.add_argument("--list", action="store_true")
    args = parser.parse_args()

    owners = inventory(args.directory, args.suite)
    shards = shard_count(len(owners))
    digest = inventory_digest(owners)
    if args.mode == "plan":
        if args.archive and shards > 1:
            bundle_runtime(args.directory, owners.values(), args.archive, args.suite)

        print("matrix=" + json.dumps({"shard": list(range(1, shards + 1))}))
        print(f"digest={digest}")
        return

    if args.digest != digest:
        raise ValueError(f"Benchmark inventory changed after planning: expected {args.digest}, found {digest}")

    selected = partition(owners, args.shard)
    batches = commands(owners, selected)
    if args.list:
        print("\n".join(selected))
        return

    print(f"Running {len(selected)} of {len(owners)} benchmarks in CodSpeed shard {args.shard}/{shards}", flush=True)
    for command in batches:
        subprocess.run(command, check=True)


if __name__ == "__main__":
    main()

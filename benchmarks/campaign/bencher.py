import argparse
from itertools import groupby
import json
import os
from pathlib import Path
import subprocess

from environment import SUITE_TARGETS


CASES_PER_JOB = 128
PEER_PROVIDERS = {"amd_libm", "boost_math", "core_math", "glibc_libm", "intel_libm", "llvm_libc", "musl", "openlibm",
                  "libmvec_sse2", "libmvec_avx2", "libmvec_avx512"}
FILTER_ESCAPES = str.maketrans({char: "\\" + char for char in r"\.^$*+?{}[|()"})


def benchmark_filter(prefix):
    return "^" + prefix.translate(FILTER_ESCAPES) if prefix else ""


def list_cases(binary, prefix=""):
    command = [binary, "--benchmark_list_tests=true", "--benchmark_filter=" + benchmark_filter(prefix)]
    return subprocess.check_output(command, text=True).splitlines()


def paired_cases(names):
    cases = [name.rsplit("/", 2) for name in names]
    workloads = {workload for workload, variant, _ in cases if variant in PEER_PROVIDERS}

    return {name for name, (workload, _, _) in zip(names, cases) if workload in workloads}


def batches(names, prefix="", eligible=None):
    kept = len(names) if eligible is None else sum(name in eligible for name in names)
    if not kept:
        return

    first_workload = names[0].rsplit("/", 2)[0] + "/"
    last_workload = names[-1].rsplit("/", 2)[0] + "/"
    if kept == len(names) and (len(names) <= CASES_PER_JOB or first_workload == last_workload):
        yield prefix, names
        return

    width = len(os.path.commonprefix((first_workload, last_workload))) + 1
    for group_prefix, group in groupby(names, key=lambda name: name[:width]):
        yield from batches(list(group), group_prefix, eligible)


def plan(directory, suite, require_peer=False):
    binaries = sorted(directory.glob("ccm_benchmark_*")) if suite == "all" else [directory / SUITE_TARGETS[suite]]
    owners = {}
    jobs = []
    for binary in binaries:
        if not binary.is_file() or not os.access(binary, os.X_OK):
            continue

        names = sorted(list_cases(binary))
        if not names:
            raise ValueError(f"{binary} registered no benchmarks")

        for name in names:
            if name in owners:
                raise ValueError(f"Duplicate benchmark {name} in {owners[name]} and {binary}")

            owners[name] = binary

        if binary.name not in SUITE_TARGETS.values():
            jobs.append((binary.name, ""))
            continue

        eligible = paired_cases(names) if require_peer else None
        for prefix, selected in batches(names, eligible=eligible):
            if prefix and sorted(list_cases(binary, prefix)) != selected:
                raise ValueError(f"{binary}: prefix {prefix!r} selects unexpected benchmarks")

            jobs.append((binary.name, prefix))

    if not owners:
        raise ValueError(f"No benchmark executables for {suite} in {directory}")

    return jobs


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("directory", type=Path)
    parser.add_argument("--suite", choices=(*SUITE_TARGETS, "all"), default="all")
    parser.add_argument("--require-peer", action="store_true", help="Only time workloads with an external peer")
    args = parser.parse_args()
    jobs = plan(args.directory.resolve(), args.suite, require_peer=args.require_peer)
    print(json.dumps([{"binary": binary, "filter": benchmark_filter(prefix)} for binary, prefix in jobs]))


if __name__ == "__main__":
    main()

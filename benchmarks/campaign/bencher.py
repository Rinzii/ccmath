import argparse
from itertools import groupby
import json
import os
from pathlib import Path
import subprocess

from environment import SUITE_TARGETS


CASES_PER_JOB = 128
FILTER_ESCAPES = str.maketrans({char: "\\" + char for char in r"\.^$*+?{}[|()"})


def benchmark_filter(prefix):
    return "^" + prefix.translate(FILTER_ESCAPES) if prefix else ""


def list_cases(binary, prefix=""):
    command = [binary, "--benchmark_list_tests=true", "--benchmark_filter=" + benchmark_filter(prefix)]
    return subprocess.check_output(command, text=True).splitlines()


def batches(names, prefix=""):
    first_workload = names[0].rsplit("/", 2)[0] + "/"
    last_workload = names[-1].rsplit("/", 2)[0] + "/"
    if len(names) <= CASES_PER_JOB or first_workload == last_workload:
        yield prefix, names
        return

    width = len(os.path.commonprefix((first_workload, last_workload))) + 1
    for group_prefix, group in groupby(names, key=lambda name: name[:width]):
        yield from batches(list(group), group_prefix)


def plan(directory, suite):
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

        for prefix, selected in batches(names):
            if prefix and sorted(list_cases(binary, prefix)) != selected:
                raise ValueError(f"{binary}: prefix {prefix!r} selects unexpected benchmarks")

            jobs.append((binary.name, prefix))

    if not jobs:
        raise ValueError(f"No benchmark executables for {suite} in {directory}")

    return jobs


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("directory", type=Path)
    parser.add_argument("--suite", choices=(*SUITE_TARGETS, "all"), default="all")
    args = parser.parse_args()
    jobs = plan(args.directory.resolve(), args.suite)
    print(json.dumps([{"binary": binary, "filter": benchmark_filter(prefix)} for binary, prefix in jobs]))


if __name__ == "__main__":
    main()

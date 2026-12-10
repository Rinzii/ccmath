import argparse
from itertools import groupby
import json
import os
from pathlib import Path
import subprocess

from environment import SUITE_TARGETS


CASES_PER_JOB = 128
HARD_POW_PROFILES = {"large_exponents", "wide_range"}
PEER_PROVIDERS = {"amd_libm", "boost_math", "core_math", "glibc_libm", "intel_libm", "llvm_libc", "musl", "openlibm",
                  "libmvec_sse2", "libmvec_avx2", "libmvec_avx512"}
FILTER_ESCAPES = str.maketrans({char: "\\" + char for char in r"\.^$*+?{}[|()"})


def benchmark_filter(prefix):
    if isinstance(prefix, tuple):
        return "^(" + "|".join(part.translate(FILTER_ESCAPES) for part in prefix) + ")"

    return "^" + prefix.translate(FILTER_ESCAPES) if prefix else ""


def list_cases(binary, prefix=""):
    command = [binary, "--benchmark_list_tests=true", "--benchmark_filter=" + benchmark_filter(prefix)]
    return subprocess.check_output(command, text=True).splitlines()


def paired_cases(names):
    cases = [name.rsplit("/", 2) for name in names]
    workloads = {workload for workload, variant, _ in cases if variant in PEER_PROVIDERS}

    return {name for name, (workload, _, _) in zip(names, cases) if workload in workloads}


def workload_profile(name):
    workload = name.rsplit("/", 2)[0]
    suite, _, profile = workload.split("/", 2)
    if profile.endswith("_hard") or (suite == "pow" and profile in HARD_POW_PROFILES):
        return "hard"

    return "common"


def batches(names, profiles):
    workloads = {"common": [], "hard": []}
    for workload, cases in groupby(names, key=lambda name: name.rsplit("/", 2)[0]):
        selected = [name for name in cases if name in profiles]
        if selected:
            workloads[profiles[selected[0]]].append((workload + "/", selected))

    for groups in workloads.values():
        prefixes = []
        selected = []
        for prefix, cases in groups:
            if selected and len(selected) + len(cases) > CASES_PER_JOB:
                yield tuple(prefixes), selected
                prefixes = []
                selected = []

            prefixes.append(prefix)
            selected.extend(cases)

        if selected:
            yield tuple(prefixes), selected


def plan(directory, suite, require_peer=False, input_profile="all"):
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
            if input_profile != "hard":
                jobs.append((binary.name, ""))

            continue

        eligible = paired_cases(names) if require_peer else names
        profiles = {name: workload_profile(name) for name in eligible}
        if input_profile != "all":
            profiles = {name: profile for name, profile in profiles.items() if profile == input_profile}

        for prefixes, selected in batches(names, profiles):
            if selected == names:
                prefix = ""
            elif len(prefixes) == 1:
                prefix = prefixes[0]
            else:
                prefix = prefixes

            if sorted(list_cases(binary, prefix)) != selected:
                raise ValueError(f"{binary}: filter {benchmark_filter(prefix)!r} selects unexpected benchmarks")

            jobs.append((binary.name, prefix))

    if not owners:
        raise ValueError(f"No benchmark executables for {suite} in {directory}")

    return jobs


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("directory", type=Path)
    parser.add_argument("--suite", choices=(*SUITE_TARGETS, "all"), default="all")
    parser.add_argument("--require-peer", action="store_true", help="Only time workloads with an external peer")
    parser.add_argument("--input-profile", choices=("all", "common", "hard"), default="all")
    args = parser.parse_args()
    jobs = plan(args.directory.resolve(), args.suite, require_peer=args.require_peer, input_profile=args.input_profile)
    print(json.dumps([{"binary": binary, "filter": benchmark_filter(prefix)} for binary, prefix in jobs]))


if __name__ == "__main__":
    main()

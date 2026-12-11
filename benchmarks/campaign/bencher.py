import argparse
from itertools import groupby
import json
import os
from pathlib import Path
import subprocess

from environment import SUITE_TARGETS


CASES_PER_JOB = 128
GCEM_CASES_PER_JOB = 96
GCEM_PROVIDERS = {"gcem", "gcem_integer"}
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


def paired_cases(names, providers):
    cases = [name.rsplit("/", 2) for name in names]
    workloads = {workload for workload, variant, _ in cases if variant in providers}

    return {name for name, (workload, _, _) in zip(names, cases) if workload in workloads}


def workload_profile(name):
    workload = name.rsplit("/", 2)[0]
    suite, _, profile = workload.split("/", 2)
    if profile.endswith("_hard") or (suite == "pow" and profile in HARD_POW_PROFILES):
        return "hard"

    return "common"


def batches(names, profiles, provider_scope):
    limit = GCEM_CASES_PER_JOB if provider_scope == "gcem" else CASES_PER_JOB
    workloads = {"common": [], "hard": []}
    for workload, cases in groupby(names, key=lambda name: name.rsplit("/", 2)[0]):
        registered = list(cases)
        selected = [name for name in registered if name in profiles]
        if selected:
            prefixes = [workload + "/"]
            if provider_scope == "gcem" or selected != registered:
                prefixes = [name.rsplit("/", 1)[0] + "/" for name in selected]

            workloads[profiles[selected[0]]].append((prefixes, selected))

    for groups in workloads.values():
        prefixes = []
        selected = []
        for workload_prefixes, cases in groups:
            if selected and len(selected) + len(cases) > limit:
                yield tuple(prefixes), selected
                prefixes = []
                selected = []

            prefixes.extend(workload_prefixes)
            selected.extend(cases)

        if selected:
            yield tuple(prefixes), selected


def plan(directory, suite, require_peer=False, input_profile="all", provider_scope="peers"):
    if suite != "all":
        binaries = [directory / SUITE_TARGETS[suite]]
    elif provider_scope == "gcem":
        binaries = [directory / target for target in SUITE_TARGETS.values()]
    else:
        binaries = sorted(directory.glob("ccm_benchmark_*"))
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

        if provider_scope == "gcem":
            baselines = {"ccmath_public", "ccmath_builtin", "ccmath_generic"}
            providers = GCEM_PROVIDERS | baselines
            eligible = [name for name in names if name.rsplit("/", 2)[1] in providers]
            eligible = paired_cases(eligible, GCEM_PROVIDERS) & paired_cases(eligible, baselines)
        else:
            eligible = [name for name in names if name.rsplit("/", 2)[1] not in GCEM_PROVIDERS]
            if require_peer:
                eligible = paired_cases(eligible, PEER_PROVIDERS)

        profiles = {name: workload_profile(name) for name in eligible}
        if input_profile != "all":
            profiles = {name: profile for name, profile in profiles.items() if profile == input_profile}

        for prefixes, selected in batches(names, profiles, provider_scope):
            if selected == names and provider_scope == "peers":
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
    parser.add_argument("--provider-scope", choices=("peers", "gcem", "all"), default="peers")
    args = parser.parse_args()
    directory = args.directory.resolve()
    scopes = ("peers", "gcem") if args.provider_scope == "all" else (args.provider_scope,)
    jobs = []
    for scope in scopes:
        batches = plan(directory, args.suite, require_peer=args.require_peer, input_profile=args.input_profile,
                       provider_scope=scope)
        jobs.extend({"binary": binary, "filter": benchmark_filter(prefix), "scope": scope} for binary, prefix in batches)

    print(json.dumps(jobs))


if __name__ == "__main__":
    main()

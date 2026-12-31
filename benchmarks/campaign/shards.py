from collections import Counter
import json
import os
from pathlib import Path
import shutil
import tarfile

import compile_bench
import environment


def assignment(registration, count):
    weights = Counter(row["symbol"] for model in registration.values() for row in model["cases"])

    if not 1 <= count <= len(weights):
        raise ValueError(f"Cannot divide {len(weights)} functions among {count} shards")

    loads = [0] * count
    placement = {}

    for symbol, weight in sorted(weights.items(), key=lambda item: (-item[1], item[0])):
        index = loads.index(min(loads))
        placement[symbol] = index + 1
        loads[index] += weight

    return placement


def select(registration, placement, number):
    selected = {}

    for mode, model in registration.items():
        cases = [row for row in model["cases"] if placement[row["symbol"]] == number]

        if cases:
            selected[mode] = dict(model, cases=cases)

    if not selected:
        raise ValueError(f"Empty or unknown shard {number}")

    return selected


def pack(bundle, build, binaries, evidence, source, gcem):
    with tarfile.open(bundle, "x:gz", compresslevel=1, dereference=True) as archive:
        for name in ("manifest.json", "build.json", "registration.json"):
            archive.add(evidence / name, name)

        for binary in binaries.values():
            archive.add(binary, binary.relative_to(build))

        corpus = build / "benchmarks/standard/corpus"
        archive.add(corpus, corpus.relative_to(build))

        for directory in (build / "benchmarks/libms").glob("*/lib"):
            if directory.parent.name != "intel_libm":
                archive.add(directory, directory.relative_to(build))

        archive.add(source / "LICENSE", "LICENSE")

        for license_file in (build / "_deps").glob("*-src/LICEN*"):
            if license_file.is_file():
                archive.add(license_file, license_file.relative_to(build))

        if gcem:
            archive.add(gcem, "gcem/include")


def unpack(bundle, build):
    build.mkdir(parents=True)

    with tarfile.open(bundle, "r:gz") as archive:
        archive.extractall(build, filter="data")

    manifest = json.loads((build / "manifest.json").read_bytes())

    for name in ("build.json", "registration.json"):
        if environment.sha256(build / name) != manifest["files"][name]:
            raise ValueError(f"Unexpected {name} in the benchmark bundle")

    if environment.sha256(build / "benchmarks/standard/corpus/corpus.json") != manifest["corpus_sha256"]:
        raise ValueError("Benchmark bundle has a different corpus")

    if Path(manifest["build_root"]) != build:
        raise ValueError(f"Restore the benchmark bundle under {manifest['build_root']}")

    if manifest["workflow"] and (manifest["workflow"], manifest["attempt"], manifest["commit"]) != (
            os.environ.get("GITHUB_RUN_ID"), os.environ.get("GITHUB_RUN_ATTEMPT"), os.environ.get("GITHUB_SHA")):
        raise ValueError("Bundle does not match this workflow")

    libraries = json.loads((build / "build.json").read_bytes())["references"]

    if "intel_libm" in libraries:
        dest = build / "benchmarks/libms/intel_libm/lib"
        dest.mkdir(parents=True)

        for name in ("libimf.so", "libintlc.so.5"):
            shutil.copyfile(Path(os.environ["ONEAPI_LIBDIR"]) / name, dest / name)

    return manifest


def verify_probes(probe, symbols, repetitions):
    modes = compile_bench.probe_modes("all", "all")
    expected = {f"compile/{mode}/" + row["name"] + ("_hard" if profile == "hard" else "")
                for row in compile_bench.workloads(None, direct=True) if row["symbol"] in symbols
                for mode, profile in modes if profile != "hard" or row["hard_profile"]}

    if not expected and probe is None:
        return

    if not probe or set(probe["summary"]) != expected or set(probe["measurements"]) != expected:
        raise ValueError("Compilation measurements do not match the assigned functions")

    for name, samples in probe["measurements"].items():
        providers = {row["parameters"]["implementation"] for row in probe["summary"][name]}

        if not {"control", "ccmath", "ccmath_generic"} <= providers or providers != set(samples):
            raise ValueError(f"Missing compiler comparison for {name}")

        if probe["repetitions"] != repetitions or any(len(values) != repetitions for values in samples.values()):
            raise ValueError(f"Missing compiler repetitions for {name}")


def merge_probes(probes):
    if not probes:
        return None

    merged = dict(probes[0], summary={}, measurements={}, omissions=[])

    for probe in probes:
        if any(merged[key] != probe[key] for key in ("compiler", "flags", "inputs", "repetitions")):
            raise ValueError("Inconsistent compiler probes")

        for key in ("summary", "measurements"):
            if merged[key].keys() & probe[key].keys():
                raise ValueError("Duplicate compilation measurement")

            merged[key].update(probe[key])

        merged["omissions"].extend(probe["omissions"])

    return merged

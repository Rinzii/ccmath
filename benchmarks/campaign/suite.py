import argparse
from collections import defaultdict
from itertools import groupby
import json
import math
import os
from pathlib import Path
import platform
import random
import shlex
import shutil
import subprocess
from tempfile import TemporaryDirectory

import numpy as np

import compile_bench
import corpus_audit
import environment
import public_api
import run
import shards
import suite_accuracy


VERSION = 2
SEED = 0x51B3DE
BLOCK_ATTEMPTS = 3
DEFAULT = "ccmath_public"
POINTER = "ccmath_pointer"
TARGETS = {DEFAULT: "standard", "ccmath_generic": "generic", "ccmath_deterministic": "deterministic",
           "platform": "platform", "ccmath_simd": "simd", "ccmath_no_simd": "no_simd"}
COUNTERS = {"CYCLES": "cycles", "INSTRUCTIONS": "instructions", "BRANCH-MISSES": "branch_misses"}
ROOT = Path(__file__).resolve().parents[2]


def baseline_for(provider):
    return POINTER if provider in public_api.NATIVE_LIBRARIES or provider == POINTER else DEFAULT


def check_call_paths(rows):
    adapters = {}
    peers = set()
    for row in rows:
        provider = row["variant"]
        key = row["precision"], row["workload"], row["measurement"]
        if "source_symbol" in row and "source_expression" in row:
            raise ValueError(f"Ambiguous call metadata for {row['name']}")

        adapter = row.get("adapter")
        if baseline_for(provider) == DEFAULT:
            if adapter:
                raise ValueError(f"Unexpected function pointer in {row['name']}")

            continue

        if not adapter or adapter != adapters.setdefault(key, adapter):
            raise ValueError(f"Mismatched scalar loops for {key}")

        if provider != POINTER:
            peers.add(key)

    baselines = {(r["precision"], r["workload"], r["measurement"]) for r in rows if r["variant"] == POINTER}
    if peers != baselines:
        raise ValueError("Native comparisons require a matched CCMath function pointer")


def cache_values(build):
    cache = {}
    for line in (build / "CMakeCache.txt").read_text().splitlines():
        field, equal, value = line.partition("=")
        if equal and not line.startswith(("#", "//")):
            cache[field.partition(":")[0]] = value

    if cache["CMAKE_BUILD_TYPE"] != "Release" or cache.get("CCM_BENCH_SUITE") != "ON":
        raise ValueError("Configure a Release build with CCM_BENCH_SUITE=ON")

    if Path(cache["CMAKE_HOME_DIRECTORY"]).resolve() != ROOT:
        raise ValueError("Build and benchmark sources must use the same checkout")

    return cache


def binaries_for(build):
    generated = build / "benchmarks/standard/generated"
    configured = (generated / "suite.cmake").read_text()
    extension = ".exe" if os.name == "nt" else ""
    return {mode: build / "benchmarks" / f"ccm_benchmark_{name}{extension}" for mode, name in TARGETS.items()
            if f"add_suite_binary({mode} " in configured}


def runtime_library(host):
    if host["system"] == "Darwin":
        return "Apple libSystem (macOS " + host["os_version"] + ")"

    if host["system"] == "Windows":
        version = environment.output(["powershell", "-NoProfile", "-Command",
                                      "(Get-Item \"$env:SystemRoot/System32/ucrtbase.dll\").VersionInfo.FileVersion"])
        return "UCRT " + version

    return " ".join(host["libc"]).strip() or platform.platform()


def reference_libraries(registrations):
    libraries = {}
    for row in registrations[DEFAULT]["cases"]:
        provider = row["variant"]
        if provider in (DEFAULT, POINTER) or provider in libraries:
            continue

        source = row["source_library"]
        libraries[provider] = {"source": source}
        if provider in public_api.NATIVE_LIBRARIES and Path(source).is_file():
            libraries[provider]["sha256"] = environment.sha256(Path(source))

    return libraries


def archive_kernel_sources(source, compilation, destination):
    destination.mkdir()
    shutil.copyfile(source / "kernel_table.inc", destination / "kernel_table.inc")
    for row in compilation:
        name = Path(row["file"]).name
        shutil.copyfile(source / name, destination / name)


def optimization_flags(command):
    tokens = shlex.split(command)
    flags = []
    for index, flag in enumerate(tokens):
        if flag in ("-arch", "-target", "--target", "-mllvm"):
            flags.extend((flag, tokens[index + 1]))
        elif flag.startswith(("-O", "-m", "-f", "-std=", "-stdlib=", "--target=", "/O", "/fp:", "/std:", "/arch:")):
            flags.append(flag)

    if any(flag.startswith(("-fno-builtin", "-fno-inline", "-ffreestanding", "/Ob0", "/Oi-", "/Od", "-O0")) for flag in flags):
        raise ValueError("Inlining and compiler builtins must be enabled for both APIs")

    return flags


def collect_build(build, output, binaries, cache):
    commands = build / "compile_commands.json"
    if not commands.exists():
        raise ValueError("Configure with CMAKE_EXPORT_COMPILE_COMMANDS=ON")

    shutil.copyfile(commands, output / commands.name)
    shutil.copyfile(build / "benchmarks/kernel-references.json", output / "kernel-references.json")
    compilation = run.read_json(commands)
    definitions = {"CCM_CONFIG_DETERMINISTIC": "ccmath_deterministic", "CCM_CONFIG_DISABLE_COMPARISON_BUILTINS": "ccmath_generic",
                   "CCM_CONFIG_DISABLE_RUNTIME_SIMD": "ccmath_no_simd"}

    records = {}
    flags = None
    for mode, binary in binaries.items():
        if not binary.is_file():
            raise FileNotFoundError(f"Build ccm_benchmark_suite first. Missing {binary}")

        sources = [row for row in compilation if f"/generated/{mode}/" in Path(row["file"]).as_posix()]
        if not sources or any((macro in row["command"]) != (mode == target)
                              for row in sources for macro, target in definitions.items()):
            raise ValueError(f"Unexpected compile definitions for {mode}")

        for source in sources:
            options = optimization_flags(source["command"])
            if flags is None:
                flags = options
            elif flags != options:
                raise ValueError(f"Different optimization flags in {source['file']}")

        directory = output / mode
        directory.mkdir()
        if mode in (DEFAULT, "platform"):
            folder = "standard-library-sources" if mode == "platform" else "public-api-sources"
            archive_kernel_sources(build / "benchmarks/standard/generated" / mode, sources, output / folder)
        else:
            archive_kernel_sources(build / "benchmarks/standard/generated" / mode, sources, directory / "sources")

        records[mode] = environment.binary_evidence(binary, directory)
        records[mode]["compile_command"] = sources[0]["command"]
        if not run.read_json(directory / "kernel-audit.json")["kernels"]:
            raise ValueError(f"No benchmark kernels in {binary}")

    return {"binaries": records, "flags": flags, "settings": {key: value for key, value in cache.items()
            if key.startswith(("CCMATH_", "CCM_BENCH", "CMAKE_CXX_", "BENCHMARK_ENABLE_", "FETCHCONTENT_SOURCE_DIR_CCM_BENCH_"))}}


def registrations_for(binaries, corpus, required_libraries=()):
    datasets = {(row["precision"], row["profile"]): row for row in corpus["datasets"]}
    if len(datasets) != len(corpus["datasets"]):
        raise ValueError("Duplicate corpus identity")

    registrations = {}
    names = set()
    signatures = {}
    verified = {}
    for mode, binary in binaries.items():
        model = json.loads(subprocess.check_output([binary, "--describe"]))
        if model["rounding"] != "nearest" or model["ftz"] or model["daz"] or model["long_double"] != corpus["long_double"]:
            raise ValueError(f"Unexpected floating-point environment for {mode}")

        if registrations and model["standard_library"] != registrations[DEFAULT]["standard_library"]:
            raise ValueError(f"Inconsistent standard library for {mode}")

        if registrations and any(model.get(k) != registrations[DEFAULT].get(k) for k in ("target_arch", "rosetta")):
            raise ValueError(f"Inconsistent execution target for {mode}")

        for row in model["cases"]:
            name = row["name"]
            if name in names or (row["variant"] != mode and (mode != DEFAULT or row["variant"] in TARGETS)):
                raise ValueError(f"Duplicate or misplaced benchmark {name}")

            names.add(name)
            key = row["precision"], row["workload"]
            dataset = datasets[key]
            path = Path(row["input_file"])
            if path not in verified:
                verified[path] = environment.sha256(path)

            row["input_sha256"] = verified[path]
            if row["input_sha256"] != dataset["binary_sha256"] or row["batch_size"] != dataset["n"]:
                raise ValueError(f"Invalid corpus for {name}")

            signature = ("symbol", "operation", "input_types", "output_types", "channels", "family")
            if any(row[field] != dataset[field] for field in signature):
                raise ValueError(f"Invalid signature for {name}")

            variants = signatures.setdefault((*key, row["measurement"]), set())
            if row["variant"] in variants:
                raise ValueError(f"Duplicate provider for {name}")

            variants.add(row["variant"])

        check_call_paths(model["cases"])
        registrations[mode] = model

    for mode in ("ccmath_simd", "ccmath_no_simd"):
        expected = set(corpus.get("simd_cases", {}).get(mode, []))
        workloads = {row["workload"] for row in registrations[DEFAULT]["cases"] if row["case_id"] in expected}
        measured = {row["workload"] for row in registrations.get(mode, {}).get("cases", []) if row["measurement"] == "throughput"}
        if workloads != measured:
            raise ValueError(f"Missing or unexpected {mode} workloads: {sorted(workloads ^ measured)}")

    timed = {key for key in datasets if not key[1].endswith("_edges")}
    if timed != {(p, w) for p, w, m in signatures if m == "throughput"}:
        raise ValueError("Benchmark registrations do not cover the input corpus")

    for (precision, workload, measurement), variants in signatures.items():
        family = datasets[precision, workload]["family"]
        required = {DEFAULT} if family == "control" else {DEFAULT, "ccmath_generic", "ccmath_deterministic"}
        if not required <= variants:
            raise ValueError(f"Missing {', '.join(sorted(required - variants))} benchmark for {workload}")

        if family != "application" and measurement == "throughput":
            if signatures.get((precision, workload, "latency")) != variants - {"ccmath_simd"}:
                raise ValueError(f"Missing dependency-chain benchmark for {workload}")

    if not names:
        raise ValueError("No registered benchmarks")

    missing = set(required_libraries) - {row["variant"] for row in registrations[DEFAULT]["cases"]}
    if missing:
        raise ValueError("No matching benchmark symbols for " + ", ".join(sorted(missing)))

    return registrations


def schedule(registrations, blocks, seed):
    rng = random.Random(seed)
    workloads = defaultdict(lambda: defaultdict(list))
    for mode, model in registrations.items():
        for row in model["cases"]:
            workloads[row["precision"], row["measurement"], row["workload"]][mode].append(row["name"])

    order = run.balanced_orders(list(registrations), rng)
    variants = {(key, mode): run.balanced_orders(names, rng)
                for key, modes in workloads.items() for mode, names in modes.items()}
    for block in range(blocks):
        groups = rng.sample(list(workloads), len(workloads))
        for start in range(0, len(groups), 256):
            selected = groups[start:start + 256]
            for mode in next(order):
                names = []
                for key in selected:
                    if mode in workloads[key]:
                        names.extend(next(variants[key, mode]))

                if names:
                    yield {"block": block, "mode": mode, "cases": names}


def paired_blocks(plan):
    for block, jobs in groupby(enumerate(plan), key=lambda entry: entry[1]["block"]):
        yield block, list(jobs)


def counters_for(binary, sample, cache):
    if cache.get("BENCHMARK_ENABLE_LIBPFM") != "ON":
        return []

    with TemporaryDirectory() as scratch:
        output = Path(scratch) / "probe.json"
        command = [binary, "--benchmark_filter=^" + sample + "$", "--benchmark_min_time=0.005s",
                   "--benchmark_out_format=json", "--benchmark_out=" + str(output)]
        for names in (list(COUNTERS), ["CYCLES", "INSTRUCTIONS"]):
            probe = subprocess.run([*command, "--benchmark_perf_counters=" + ",".join(names)], capture_output=True)
            if probe.returncode == 0:
                rows = run.read_json(output)["benchmarks"]
                if len(rows) == 1 and all(rows[0].get(key, 0) > 0 for key in ("CYCLES", "INSTRUCTIONS")):
                    return [key for key in names if key in rows[0]]

    return []


def measure(binaries, registrations, plan, output, counters, seconds, warmup, *, worker_options=None):
    raw = output / "raw"
    raw.mkdir()
    environment.write_json(output / "schedule.json", plan)
    digest = environment.sha256(output / "schedule.json")
    env = {k: v for k, v in os.environ.items() if not k.startswith("BENCHMARK_")}
    order = output / "order.txt"
    env["CCMATH_BENCHMARK_ORDER"] = str(order)
    options = [f"--benchmark_min_time={seconds}s", f"--benchmark_min_warmup_time={warmup}",
               "--benchmark_repetitions=1", "--benchmark_out_format=json"]
    if counters:
        options.append("--benchmark_perf_counters=" + ",".join(counters))

    def measure_job(index, job, log):
        block, mode, names = job["block"], job["mode"], job["cases"]
        order.write_text("\n".join(names) + "\n")
        path = raw / f"{index}.json"
        subprocess.run([binaries[mode], *options, f"--benchmark_out={path}",
                        f"--benchmark_context=plan_sha256={digest},block_id={block}"],
                       env=env, check=True, stdout=subprocess.DEVNULL, stderr=log, **(worker_options or {}))
        expected = {key: json.dumps(registrations[mode][key]) if key in ("ftz", "daz") else registrations[mode][key]
                    for key in ("timing_backend", "rounding", "ftz", "daz")}
        context = run.verify_block(path, names, block, digest, expected)["context"]
        return context["compiler"], context["library_version"]

    toolchain = None
    with (output / "runner.log").open("xb") as log:
        for block, jobs in paired_blocks(plan):
            print(f"Measuring paired block {block + 1}", flush=True)
            for attempt in range(1, BLOCK_ATTEMPTS + 1):
                interruption = None
                for index, job in jobs:
                    try:
                        current = measure_job(index, job, log)
                    except run.InterruptedMeasurement as error:
                        interruption = error
                        continue

                    toolchain = toolchain or current
                    if current != toolchain:
                        raise ValueError("Inconsistent runtime compiler or Google Benchmark version")

                if not interruption:
                    break

                if attempt == BLOCK_ATTEMPTS:
                    raise interruption

                print(f"Repeating paired block {block + 1} after {interruption}", flush=True)
                rejected = output / "rejected" / f"{block}-{attempt}"
                rejected.mkdir(parents=True)
                for index, _ in jobs:
                    (raw / f"{index}.json").rename(rejected / f"{index}.json")

    return toolchain


def observations(output, plan, cases, blocks, counters):
    samples = {name: [None] * blocks for name in cases}
    counts = defaultdict(lambda: defaultdict(list))
    scale = {"ns": 1, "us": 1000, "ms": 1_000_000, "s": 1_000_000_000}
    for index, job in enumerate(plan):
        rows = run.read_json(output / "raw" / f"{index}.json")["benchmarks"]
        for name, row in zip(job["cases"], rows, strict=True):
            count = cases[name]["batch_size"]
            ns = row["real_time"] * scale[row["time_unit"]] / count
            if not math.isclose(row["items_per_second"] * ns, 1e9, rel_tol=1e-4):
                raise ValueError(f"Incorrect batch normalization for {name}")

            if row["name"] != name or samples[name][job["block"]] is not None:
                raise ValueError(f"Unexpected sample for {name}")

            samples[name][job["block"]] = ns
            for key in counters:
                if not math.isfinite(row[key]) or row[key] < 0:
                    raise ValueError(f"Invalid {key} for {name}")

                counts[name][COUNTERS[key]].append(row[key] / count)

    if any(None in values for values in samples.values()):
        raise ValueError("Incomplete paired measurements")

    return samples, counts


def bootstrap_draws(blocks, resamples, seed):
    return np.random.default_rng(seed).integers(blocks, size=(resamples, blocks))


def estimate(values, draws):
    median = float(np.median(values))
    low, high = np.quantile(np.median(values[draws], axis=1), (0.025, 0.975))
    return [median, float(low), float(high)]


def paired_speedup(reference, values, draws):
    return np.exp(estimate(np.log(np.divide(reference, values)), draws)).tolist()


def summarize(cases, samples, counts, accuracy, resamples, seed):
    draws = bootstrap_draws(len(next(iter(samples.values()))), resamples, seed)
    references = {(r["precision"], r["measurement"], r["workload"], r["variant"]): np.array(samples[name])
                  for name, r in cases.items() if r["variant"] in (DEFAULT, POINTER)}
    rows = []
    for name, case in cases.items():
        values = np.array(samples[name])
        reference = baseline_for(case["variant"])
        baseline = references[case["precision"], case["measurement"], case["workload"], reference]
        fields = ("case_id", "workload", "measurement", "precision", "symbol", "family", "profile", "variant",
                  "input_sha256", "batch_size", "input_types", "output_types")
        row = {key: case[key] for key in fields}
        if "source_expression" in case:
            row["source_expression"] = case["source_expression"]

        row["ns"] = estimate(values, draws)
        row["calls_per_second"] = 1e9 / row["ns"][0]
        row["baseline"] = reference
        row["speedup"] = paired_speedup(baseline, values, draws)
        row["counters"] = {key: float(np.median(raw)) for key, raw in counts.get(name, {}).items()}
        row["accuracy"] = suite_accuracy.quality_for(accuracy, case)
        rows.append(row)

    return rows


def compiler_probes(compiler, function, repetitions, gcem, symbols=None):
    identity = compile_bench.compiler_identification(compiler)
    resources = {}
    omissions = []
    rows = list(compile_bench.workloads(function, direct=True))
    if symbols is not None:
        rows = [row for row in rows if row["symbol"] in symbols]
        if not rows:
            return None

    if not rows:
        raise ValueError("No matching constant initialization probes")

    modes = compile_bench.probe_modes("all", "all")
    timings = compile_bench.measure(rows, modes, compiler, identity, 64, repetitions, gcem,
                                    direct_ccmath_paths=True, resources=resources, omissions=omissions)
    return {"compiler": identity, "flags": compile_bench.FLAGS, "inputs": 64, "repetitions": repetitions,
            "measurements": resources, "summary": timings, "omissions": omissions}


def measurement_host(args, registrations):
    if args.stabilize:
        from stability import stable_host

        host = stable_host(args.cpu)
    else:
        host = environment.host_info(args.cpu)

    host.update({key: registrations[DEFAULT][key] for key in ("target_arch", "rosetta") if key in registrations[DEFAULT]})
    if os.environ.get("ImageVersion"):
        host["runner_image"] = os.environ["ImageVersion"]

    if args.guest_host:
        host["guest_host"] = args.guest_host

    return host


def prepare(args):
    build = args.build_dir.resolve()
    cache = cache_values(build)
    binaries = binaries_for(build)
    output = args.output.resolve()
    output.mkdir(parents=True)
    corpus_file = build / "benchmarks/standard/corpus/corpus.json"
    corpus = run.read_json(corpus_file)
    shutil.copyfile(corpus_file, output / "corpus.json")
    registrations = registrations_for(binaries, corpus, args.require_library)
    audit = corpus_audit.inspect_inputs(corpus_file.parent, corpus)
    environment.write_json(output / "input-audit.json", audit)
    environment.write_json(output / "registration.json", registrations)
    if args.check_api:
        inventory = public_api.inventory(args.check_api)
        declarations = public_api.select_functions(inventory["functions"], cache.get("CCM_BENCHMARK_FUNCTION") or None)
        environment.write_json(output / "coverage.json", public_api.coverage_report(declarations, registrations[DEFAULT]))

    host = measurement_host(args, registrations)
    build_record = collect_build(build, output, binaries, cache)
    build_record["references"] = reference_libraries(registrations)
    environment.write_json(output / "build.json", build_record)
    configuration = {"blocks": args.blocks, "seconds": args.seconds, "warmup": args.warmup,
                     "seed": SEED, "resamples": args.resamples, "counters": []}
    sources = environment.source_evidence(ROOT, output)
    dirty = bool(sources["untracked_sources"] or (output / sources["tracked_changes"]["file"]).stat().st_size)
    manifest = {"version": VERSION, "commit": sources["git_commit"], "dirty": dirty, "started": run.now(), "host": host,
                "sources": sources,
                "python": platform.python_version(), "numpy": np.__version__,
                "runtime_library": runtime_library(host), "standard_library": registrations[DEFAULT]["standard_library"],
                "compiler_path": cache["CMAKE_CXX_COMPILER"], "flags": build_record["flags"],
                "configuration": configuration, "corpus_sha256": environment.sha256(corpus_file),
                "long_double": corpus["long_double"], "simd": corpus.get("simd"), "workflow": os.environ.get("GITHUB_RUN_ID"),
                "attempt": os.environ.get("GITHUB_RUN_ATTEMPT"), "runner": os.environ.get("CCM_BENCH_RUNNER", "local")}

    return binaries, registrations, build_record, manifest


def finish(output, manifest):
    manifest["completed"] = run.now()
    manifest["files"] = {p.relative_to(output).as_posix(): environment.sha256(p)
                         for p in output.rglob("*") if p.is_file() and p.name != "manifest.json"}
    environment.write_json(output / "manifest.json", manifest)


def restore(args):
    build = args.build_dir.resolve()
    manifest = shards.unpack(args.bundle, build)
    record = run.read_json(build / "build.json")
    extension = ".exe" if os.name == "nt" else ""
    binaries = {mode: build / "benchmarks" / f"ccm_benchmark_{TARGETS[mode]}{extension}" for mode in record["binaries"]}
    for mode, binary in binaries.items():
        if environment.sha256(binary) != record["binaries"][mode]["binary_sha256"]:
            raise ValueError(f"Executable does not match the build: {mode}")

    corpus = run.read_json(build / "benchmarks/standard/corpus/corpus.json")
    registration = registrations_for(binaries, corpus)
    if registration != run.read_json(build / "registration.json") or reference_libraries(registration) != record["references"]:
        raise ValueError("Worker registrations or libraries differ from the build")

    host = measurement_host(args, registration)
    if runtime_library(host) != manifest["runtime_library"]:
        raise ValueError("Worker uses a different runtime library")

    if os.environ.get("CCM_BENCH_RUNNER", "local") != manifest["runner"]:
        raise ValueError("Build and measurement runner types differ")

    args.output.mkdir(parents=True)
    manifest.update(host=host, started=run.now(), shard=args.shard, parent=environment.sha256(build / "manifest.json"))
    manifest.pop("completed")
    manifest.pop("files")

    return binaries, registration, record, manifest


def collect(args):
    build = args.build_dir.resolve()
    output = args.output.resolve()
    symbols = None
    if args.shard is not None:
        binaries, registered, build_record, manifest = restore(args)
        registrations = shards.select(registered, manifest["placement"], args.shard)
        symbols = {row["symbol"] for row in registrations[DEFAULT]["cases"]}
    else:
        binaries, registered, build_record, manifest = prepare(args)
        registrations = registered
        if args.parts is not None:
            manifest.update(parts=args.parts, placement=shards.assignment(registered, args.parts), build_root=str(build),
                            compile_compiler=args.compile_compiler, compile_repetitions=args.compile_repetitions)
            finish(output, manifest)
            shards.pack(args.bundle, build, binaries, output, ROOT, args.gcem_include)
            return

    cases = {row["name"]: row for model in registrations.values() for row in model["cases"]}
    config = manifest["configuration"]
    counters = counters_for(binaries[DEFAULT], next(iter(cases)), build_record["settings"])
    config["counters"] = counters
    worker_options = {}
    if args.stabilize:
        import stability

        worker_options = stability.worker_options()
        manifest["host"]["stability"]["process_options"] = worker_options

    environment.write_json(output / "manifest.json", manifest)

    plan = list(schedule(registrations, config["blocks"], config["seed"]))
    manifest["compiler"], manifest["google_benchmark"] = measure(
        binaries, registrations, plan, output, counters, config["seconds"], config["warmup"], worker_options=worker_options)
    samples, counts = observations(output, plan, cases, config["blocks"], counters)
    for mode, binary in binaries.items():
        if environment.sha256(binary) != build_record["binaries"][mode]["binary_sha256"]:
            raise ValueError(f"Executable changed during timing: {mode}")

    if registered != registrations_for(binaries, run.read_json(build / "benchmarks/standard/corpus/corpus.json")):
        raise ValueError("Benchmark registration changed during timing")

    if build_record["references"] != reference_libraries(registered):
        raise ValueError("Reference libraries changed during timing")

    print("Checking outputs and MPFR accuracy", flush=True)
    accuracy = suite_accuracy.collect({mode: binaries[mode] for mode in registrations}, registrations, output,
                                      subset=args.shard is not None)
    rows = summarize(cases, samples, counts, accuracy, config["resamples"], config["seed"])
    environment.write_json(output / "metrics.json", rows)
    compiler = manifest.get("compile_compiler", args.compile_compiler)
    if compiler:
        print("Measuring compilation and constant initialization", flush=True)
        include = build / "gcem/include" if args.shard is not None else args.gcem_include
        probes = compiler_probes(compiler, build_record["settings"].get("CCM_BENCHMARK_FUNCTION"),
                                 manifest.get("compile_repetitions", args.compile_repetitions), include, symbols)
        if probes:
            environment.write_json(output / "compile.json", probes)

    finish(output, manifest)
    print(f"Measured {len(rows)} cases across {len(binaries)} builds", flush=True)


def main():
    parser = argparse.ArgumentParser(description="Collect paired CCMath throughput, dependency-chain latency and accuracy.")
    parser.add_argument("--build-dir", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--blocks", type=int, default=12)
    parser.add_argument("--seconds", type=float, default=0.032 if os.name == "nt" else run.SAMPLE_SECONDS)
    parser.add_argument("--warmup", type=float, default=run.WARMUP_SECONDS)
    parser.add_argument("--resamples", type=int, default=10000)
    parser.add_argument("--cpu", type=int)
    parser.add_argument("--guest-host", help="Physical CPU and virtualization backend when running inside a guest")
    parser.add_argument("--check-api", metavar="CLANGXX")
    parser.add_argument("--require-library", action="append", choices=public_api.NATIVE_LIBRARIES, default=[])
    parser.add_argument("--compile-compiler")
    parser.add_argument("--compile-repetitions", type=int, default=7)
    parser.add_argument("--gcem-include", type=Path)
    parser.add_argument("--bundle", type=Path)
    parser.add_argument("--stabilize", action="store_true")
    split = parser.add_mutually_exclusive_group()
    split.add_argument("--parts", type=int)
    split.add_argument("--shard", type=int)
    args = parser.parse_args()
    if args.stabilize and args.parts is not None:
        parser.error("--stabilize applies to measurements only")

    if (args.bundle is not None) != (args.parts is not None or args.shard is not None):
        parser.error("Use --bundle with --parts to prepare a build or --shard to measure it")

    if (args.blocks < 3 or args.compile_repetitions < 3 or args.resamples < 1000 or
            not all(math.isfinite(x) and x > 0 for x in (args.seconds, args.warmup))):
        parser.error("Require at least 3 blocks, 1000 bootstrap draws and positive timing and warmup durations")

    collect(args)


if __name__ == "__main__":
    main()

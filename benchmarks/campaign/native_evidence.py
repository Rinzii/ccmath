import argparse
from collections import defaultdict
from datetime import datetime, timezone
import json
import os
from pathlib import Path
import platform
import subprocess
from tempfile import TemporaryDirectory

import bencher
import compile_bench
import environment
import report_accuracy


def host(binary, compiler, architecture="aarch64"):
    system = platform.system()
    machines = {"x86_64", "amd64"} if architecture == "x64" else {"aarch64", "arm64"}
    platforms = {"Linux"} if architecture == "x64" else {"Linux", "Darwin"}

    if platform.machine().lower() not in machines or system not in platforms:
        raise ValueError(f"Expected a native {architecture} host")

    executable = environment.output(["file", "-Lb", binary]).lower().replace("x86-64", "x86_64")

    if not any(name in executable for name in machines):
        raise ValueError(f"Expected a {architecture} executable: {binary}")

    banner = environment.output([compiler, "--version"])
    target = environment.output([compiler, "-dumpmachine"]).split("-")[0]

    if "clang version " not in banner or target not in machines:
        raise ValueError(f"Expected Clang targeting {architecture}")

    if system == "Darwin":
        model = environment.output(["sysctl", "-n", "machdep.cpu.brand_string"])
        version = "macOS " + platform.mac_ver()[0]
    else:
        cpu = environment.proc_fields(Path("/proc/cpuinfo"))
        model = cpu.get("model name") or cpu.get("Hardware")

        if not model:
            model = " ".join(f"{field} {cpu[field]}" for field in ("CPU implementer", "CPU part", "CPU revision") if field in cpu)

        if not model:
            raise ValueError("The CPU model was not reported")

        version = "Linux " + platform.release()

    git = ["git", "-C", compile_bench.ROOT, "rev-parse"]

    return {
        "architecture": architecture, "platform": system,
        "compiler": "clang " + banner.partition("clang version ")[2].split()[0],
        "commit": os.environ.get("GITHUB_SHA") or environment.output([*git, "HEAD"]),
        "branch": os.environ.get("GITHUB_REF_NAME") or environment.output([*git, "--abbrev-ref", "HEAD"]),
        "runUrl": os.environ.get("BENCHER_WORKFLOW_URL"),
        "cpus": [model, f"{os.cpu_count()} logical CPUs", version],
        "collected": datetime.now(timezone.utc).strftime("%Y-%m-%d %H:%M UTC"),
    }


def collect_compile(output, compiler, function, input_profile, gcem_include):
    if gcem_include is not None and not (gcem_include / "gcem.hpp").is_file():
        raise ValueError("--gcem-include must point at a directory containing gcem.hpp")

    if environment.output([compiler, "-dumpmachine"]).split("-")[0] not in {"aarch64", "arm64"}:
        raise ValueError("Expected GCC targeting AArch64 for constant initialization")

    compiler_id = compile_bench.compiler_identification(compiler)
    modes = compile_bench.probe_modes("constant-init", input_profile)
    probes = defaultdict(list)

    for row in compile_bench.workloads(function, direct=True):
        if input_profile != "hard" or row["hard_profile"]:
            probes[row["symbol"]].append(row)

    files = []

    for index, symbol in enumerate(sorted(probes)):
        measurements = compile_bench.measure(probes[symbol], modes, compiler, compiler_id, 64, bencher.COMPILE_REPETITIONS,
                                             gcem_include, direct_ccmath_paths=True, gcc_builtins=True)
        filename = f"compile-{index}.json"
        environment.write_json(output / filename, measurements)
        files.append(filename)

    return files


def collect_runtime(binary, output, input_profile, provider_scope, compiler):
    batches = []
    jobs = bencher.jobs(binary.parent, "standard", input_profile=input_profile, provider_scope=provider_scope)

    for index, job in enumerate(jobs):
        command = [binary, "--benchmark_filter=" + job["filter"]]
        cases = subprocess.check_output([*command, "--benchmark_list_tests=true"], text=True).splitlines()

        if not cases:
            raise ValueError(f"No registered cases for {job['filter']}")

        path = output / f"runtime-{index}.json"
        subprocess.run([*command, *job["arguments"], "--benchmark_report_aggregates_only=true",
                        f"--benchmark_out={path}", "--benchmark_out_format=json"], check=True)
        measured = json.loads(path.read_bytes())["context"]["compiler"]

        if measured.lower() != compiler:
            raise ValueError(f"Runtime compiler {measured} differs from {compiler}")

        batches.append({"scope": job["scope"], "file": path.name, "cases": cases})

    return batches


def collect_accuracy(binary, output, cases, input_profile):
    profile = {"all": None, "common": "ordinary", "hard": "hard"}[input_profile]

    if not any(row["variant"] == report_accuracy.GENERIC and report_accuracy.eligible(row, profile) for row in cases):
        return []

    with TemporaryDirectory() as directory:
        dump = Path(directory)
        subprocess.run([binary, "--dump", dump], check=True)
        accuracy = report_accuracy.analyze(dump, profile=profile)

    environment.write_json(output / "accuracy.json", accuracy)

    return ["accuracy.json"]


def collect(binary, output, compiler, compile_compiler, function="", input_profile="all", provider_scope="all", gcem_include=None):
    if binary.name != environment.SUITE_TARGETS["standard"]:
        raise ValueError("Expected the standard benchmark executable")

    for path in output.iterdir():
        if path.name in {"native.json", "accuracy.json"} or path.match("runtime-*.json") or path.match("compile-*.json"):
            raise FileExistsError(path)

    cases = json.loads((output / "registration.json").read_bytes())["cases"]

    if function and {row["symbol"] for row in cases} != {function}:
        raise ValueError("Configure CCM_BENCHMARK_FUNCTION to match --function")

    manifest = host(binary, compiler)
    manifest["runtimeRepetitions"] = bencher.RUNTIME_REPETITIONS
    manifest["compileRepetitions"] = bencher.COMPILE_REPETITIONS
    manifest["compile"] = collect_compile(output, compile_compiler, function, input_profile, gcem_include)
    manifest["runtime"] = collect_runtime(binary, output, input_profile, provider_scope, manifest["compiler"])
    manifest["accuracy"] = collect_accuracy(binary, output, cases, input_profile)
    environment.write_json(output / "native.json", manifest)


def main():
    parser = argparse.ArgumentParser(description="Collect native AArch64 benchmark evidence.")
    parser.add_argument("--binary", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--compiler", required=True)
    parser.add_argument("--compile-compiler", required=True)
    parser.add_argument("--function", default="")
    parser.add_argument("--input-profile", choices=("all", "common", "hard"), default="all")
    parser.add_argument("--provider-scope", choices=("all", "peers", "gcem"), default="all")
    parser.add_argument("--gcem-include", type=Path)
    args = parser.parse_args()
    collect(args.binary.absolute(), args.output, args.compiler, args.compile_compiler, args.function,
            args.input_profile, args.provider_scope, args.gcem_include)


if __name__ == "__main__":
    main()

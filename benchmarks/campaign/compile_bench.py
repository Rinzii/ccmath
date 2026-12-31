import argparse
import json
from math import ldexp
import os
from pathlib import Path
from random import Random
from statistics import mean, median, stdev
import subprocess
import sys
from tempfile import TemporaryDirectory
from time import perf_counter_ns


ROOT = Path(__file__).resolve().parents[2]
STANDARD = ROOT / "benchmarks" / "src" / "standard"
sys.path.insert(0, str(STANDARD))
from hard_inputs import hard_values
from header_kernels import header_call
from prepare_corpus import interval
from registry import CPP_TYPES, OPERANDS, ccmath_path_operation, generic_header, generic_symbol, load_families


FUNCTIONS = ("ccm::pow", "ccm::sqrt", "ccm::sin", "ccm::cos")
MODES = ("runtime", "constant-init")
PROFILES = ("common", "hard")
PRECISIONS = {"f32": "f", "f64": ""}
FLAGS = ("-std=c++20", "-O3", "-fno-fast-math", "-ffp-contract=off", "-c")
GCEM_COMPILE_REFERENCE = 1.25


def workloads(function, *, direct=False):
    for rows in load_families(function=function or "").values():
        for row in rows:
            supported = ccmath_path_operation(row) if direct else row["symbol"] in FUNCTIONS

            if supported and all(typ in PRECISIONS for typ in row["inputs"]):
                yield row


def probe_modes(mode, input_profile):
    modes = MODES if mode == "all" else (mode,)
    profiles = PROFILES if input_profile == "all" else (input_profile,)

    return [(mode, profile) for mode in modes for profile in profiles
            if mode == "constant-init" or profile == "common"]


def common_inputs(row, index, count):
    values = []

    for axis, domain in enumerate(row["domains"]):
        lo, hi = interval(domain)
        position = ((index + axis * (count // 3)) % count + 0.5) / count
        values.append(lo + (hi - lo) * position)

    return values


def hard_inputs(row, index, count):
    if row["symbol"] not in FUNCTIONS:
        return tuple(float(value) for value in hard_values(row, {}, Random(f"{row['name']}:{index}")))

    binary32 = row["inputs"][0] == "f32"
    count_bits = (count - 1).bit_length()
    fraction = ldexp(index + 1, -1 - count_bits)

    if row["symbol"] == "ccm::pow":
        fraction_bits = 23 if binary32 else 52
        direction = -1 if index % 2 else 1
        base = 1.0 + direction * ldexp(index + 1, -fraction_bits - (direction < 0))
        exponent = ldexp(1.0 + fraction, (28 if binary32 else 58) - count_bits)

        return base, -exponent if index & 2 else exponent

    if row["symbol"] == "ccm::sqrt":
        exponent = (126 if binary32 else 1022) - index % 3

        return (ldexp(1.0 + fraction, exponent),)

    exponent = (18 if binary32 else 20) + index % 3
    magnitude = ldexp(1.0 + fraction, exponent)

    return (-magnitude if index % 2 else magnitude,)


def literal_row(row, index, count, profile):
    values = hard_inputs(row, index, count) if profile == "hard" else common_inputs(row, index, count)
    literals = [value.hex() + PRECISIONS[typ] for value, typ in zip(values, row["inputs"])]

    return "Input{" + ", ".join(literals) + "}"


def gcc_builtin(row):
    return "__builtin_" + row["symbol"].removeprefix("ccm::") + PRECISIONS[row["outputs"][0]]


def render_source(row, mode, count, implementation="ccmath", profile="common"):
    names = OPERANDS[:len(row["inputs"])]
    fields = "\n".join(f"    {CPP_TYPES[typ]} {name};" for name, typ in zip(names, row["inputs"]))
    result = CPP_TYPES[row["outputs"][0]]
    symbol = row["symbol"].removeprefix("ccm::")

    if implementation == "control":
        include = ""
        call = f"static_cast<{result}>({names[0]})"
    elif implementation == "gcem":
        include = '#include "gcem.hpp"\n\n'
        call = header_call(row, "gcem", CPP_TYPES)[1][0].removeprefix("r0 = ").removesuffix(";")
    elif implementation in ("ccmath_generic", "gcc_builtin"):
        arguments = ", ".join(name if CPP_TYPES[typ] == result else f"static_cast<{result}>({name})"
                              for name, typ in zip(names, row["inputs"]))

        if implementation == "gcc_builtin":
            if mode != "constant-init":
                raise ValueError("GCC builtins are only measured for constant initialization")

            include = ""
            call = f"{gcc_builtin(row)}({arguments})"
        else:
            include = f'#include "{generic_header(row["family"], symbol)}"\n\n'
            call = f"{generic_symbol(symbol)}({arguments})"
    elif implementation == "ccmath":
        include = f'#include "ccmath/math/{row["family"]}/{symbol}.hpp"\n\n'
        call = f"ccm::{symbol}({', '.join(names)})"
    else:
        raise ValueError(f"Unknown compiler probe implementation: {implementation}")

    common = f"""{include}#include <array>
#include <cstddef>

struct Input
{{
{fields}
}};

using Inputs = std::array<Input, {count}>;
using Outputs = std::array<{result}, {count}>;

constexpr {result} evaluate(const Input & input)
{{
    const auto & [{', '.join(names)}] = input;
    return {call};
}}
"""

    if mode == "runtime":
        return common + """
Outputs ccm_bench_runtime(const Inputs & inputs)
{
    Outputs outputs{};
    for (std::size_t index = 0; index < outputs.size(); ++index)
    {
        outputs[index] = evaluate(inputs[index]);
    }

    return outputs;
}
"""

    initializers = "\n".join(f"constexpr auto result_{index} = evaluate({literal_row(row, index, count, profile)});"
                             for index in range(count))
    elements = "\n".join(f"    result_{index}," for index in range(count))

    return common + f"""
{initializers}

extern constexpr Outputs ccm_bench_constant_init{{{{
{elements}
}}}};
"""


def compile_once(command, resources=None):
    if resources is not None:
        options = ["-l"] if sys.platform == "darwin" else ["-f", "%M max_rss_kib"]
        command = ["/usr/bin/time", *options, *command]

    start = perf_counter_ns()
    compiled = subprocess.run(command, check=True, stderr=subprocess.PIPE, text=True, env={**os.environ, "LC_ALL": "C"})
    elapsed = perf_counter_ns() - start

    if resources is not None:
        suffix = "maximum resident set size" if sys.platform == "darwin" else "max_rss_kib"
        rss, = [int(line.split()[0]) for line in compiled.stderr.splitlines() if line.endswith(suffix)]
        resources.append({"wall_ns": elapsed, "peak_rss_bytes": rss if sys.platform == "darwin" else rss * 1024,
                          "object_bytes": Path(command[-1]).stat().st_size})
    elif compiled.stderr:
        print(compiled.stderr, end="", file=sys.stderr)

    return elapsed


def report(samples, compiler_id, inputs, *, gcc_builtins=False):
    timings = {case: mean(times) for case, times in samples.items()}

    benchmarks = {}

    for (name, implementation), elapsed in timings.items():
        if implementation == "gcem":
            baseline_impl = "ccmath_generic" if (name, "ccmath_generic") in timings else "ccmath"
            baseline_label = "CCMath Generic" if baseline_impl == "ccmath_generic" else "CCMath"
            baseline = timings[name, baseline_impl]
            ratio = elapsed / baseline
            status = "within" if ratio <= GCEM_COMPILE_REFERENCE else "above"
            print(f"{name} GCEM: {elapsed:.0f} ns vs {baseline:.0f} ns "
                  f"for {baseline_label} ({ratio:.3f}x, {status} {GCEM_COMPILE_REFERENCE:.2f}x reference)")

        times = samples[name, implementation]
        latency = {"mean": elapsed, "median": median(times)}

        if len(times) > 1:
            latency["std_dev"] = stdev(times)

        parameters = {"compiler": compiler_id, "inputs": inputs, "implementation": implementation}

        if gcc_builtins and implementation == "ccmath_generic" and name.startswith("compile/constant-init/"):
            parameters["gcc_builtin_supported"] = "yes" if (name, "gcc_builtin") in timings else "no"

        benchmarks.setdefault(name, []).append({
            "parameters": parameters,
            "measures": {"latency": latency},
        })

    return benchmarks


def is_gcc(compiler):
    banner = subprocess.check_output([compiler, "-v"], stderr=subprocess.STDOUT, text=True, env={**os.environ, "LC_ALL": "C"})

    return any(line.startswith("gcc version ") for line in banner.splitlines())


def supports_gcc_builtin(command_prefix, source, row):
    command = [*command_prefix, "-fsyntax-only", "-fno-diagnostics-show-caret", "-fdiagnostics-color=never", "-fmessage-length=0", str(source)]
    probe = subprocess.run(command, stderr=subprocess.PIPE, text=True, env={**os.environ, "LC_ALL": "C"})

    if probe.returncode == 0:
        return True

    errors = [line for line in probe.stderr.splitlines() if "in 'constexpr' expansion of" not in line]

    if probe.returncode == 1 and errors and all(f": error: '{gcc_builtin(row)}(" in line and
                                              line.endswith(")' is not a constant expression") for line in errors):
        return False

    print(probe.stderr, end="", file=sys.stderr)
    probe.check_returncode()


def measure(rows, modes, compiler, compiler_id, inputs, repetitions, gcem_include, *, direct_ccmath_paths=False,
            gcc_builtins=None, resources=None, omissions=None):
    if gcc_builtins is not False:
        enabled = any(mode == "constant-init" for mode, _ in modes) and is_gcc(compiler)

        if gcc_builtins and not enabled:
            raise ValueError("--gcc-builtins requires GCC and a constant initialization probe")

        gcc_builtins = enabled

    command_prefix = [compiler, *FLAGS, f"-I{ROOT / 'include'}"]

    if gcem_include is not None:
        command_prefix.append(f"-I{gcem_include}")

    baseline = "ccmath_generic" if direct_ccmath_paths else "ccmath"

    with TemporaryDirectory(prefix="ccmath-compile-") as temp:
        directory = Path(temp)
        commands = {}

        for row in rows:
            for mode, profile in modes:
                if profile == "hard" and not row["hard_profile"]:
                    continue

                workload = row["name"] + ("_hard" if profile == "hard" else "")
                name = f"compile/{mode}/{workload}"
                peers = ("gcem",) if gcem_include and header_call(row, "gcem", CPP_TYPES)[0] else ()

                if gcc_builtins and mode == "constant-init":
                    peers += ("gcc_builtin",)

                implementations = (baseline,) if resources is None else ("ccmath", "ccmath_generic")

                for implementation in (*implementations, *peers, "control"):
                    source = directory / f"{workload}-{mode}-{implementation}.cpp"
                    source.write_text(render_source(row, mode, inputs, implementation, profile), encoding="utf-8")

                    if implementation == "gcc_builtin" and not supports_gcc_builtin(command_prefix, source, row):
                        if omissions is not None:
                            omissions.append({"name": name, "implementation": implementation, "reason": "Not a constant expression"})

                        print(f"{name} GCC builtin omitted: GCC cannot evaluate all inputs at compile time")
                        continue

                    commands[name, implementation] = [*command_prefix, str(source), "-o", str(source.with_suffix(".o"))]

        samples = {case: [] for case in commands}

        for index in range(repetitions + 1):
            cases = list(samples if index % 2 == 0 else reversed(samples))

            for case in cases:
                try:
                    if resources is None or index == 0:
                        elapsed = compile_once(commands[case])
                    else:
                        name, implementation = case
                        raw = resources.setdefault(name, {}).setdefault(implementation, [])
                        elapsed = compile_once(commands[case], raw)
                except subprocess.CalledProcessError as error:
                    name, implementation = case

                    if implementation != "gcem" or index != 0 or error.returncode != 1:
                        if error.stderr:
                            print(error.stderr, end="", file=sys.stderr)

                        raise

                    if omissions is not None:
                        diagnostic = next((line.partition("error: ")[2] for line in (error.stderr or "").splitlines()
                                           if "error: " in line), "Compiler rejected the probe")
                        omissions.append({"name": name, "implementation": implementation, "reason": diagnostic[:240]})
                    elif error.stderr:
                        print(error.stderr, end="", file=sys.stderr)

                    print(f"{name} GCEM omitted: the compiler could not build the probe")
                    del samples[case]
                    continue

                if index > 0:
                    samples[case].append(elapsed)

    return report(samples, compiler_id, inputs, gcc_builtins=gcc_builtins)


def positive_int(text):
    value = int(text)

    if value <= 0:
        raise argparse.ArgumentTypeError("Enter a positive integer")

    return value


def compiler_identification(compiler):
    banner = subprocess.check_output([compiler, "--version"], text=True).partition("\n")[0]
    intel_prefix = "Intel(R) oneAPI DPC++/C++ Compiler "

    if banner.startswith(intel_prefix):
        version = banner.removeprefix(intel_prefix).split()[0]
    else:
        version = subprocess.check_output([compiler, "-dumpfullversion", "-dumpversion"], text=True).strip()

    return f"{Path(compiler).name} {version}"


def main():
    parser = argparse.ArgumentParser(description="Measure elapsed compiler time for runtime and constant initialization probes.")
    parser.add_argument("--compiler", default=os.environ.get("CXX", "c++"))
    parser.add_argument("--function")
    parser.add_argument("--mode", choices=("all", *MODES), default="all")
    parser.add_argument("--input-profile", choices=("all", *PROFILES), default="all")
    parser.add_argument("--inputs", type=positive_int, default=64)
    parser.add_argument("--repetitions", type=positive_int, default=3)
    parser.add_argument("--gcem-include", type=Path, help="Compare GCEM and CCMath for both compile modes.")
    parser.add_argument("--gcc-builtins", action="store_true", default=None,
                        help="Require GCC for constant initialization comparisons with its builtins.")
    parser.add_argument("--direct-ccmath-paths", action="store_true",
                        help="Compile the CCMath generic path directly.")
    parser.add_argument("--list-functions", action="store_true")
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    rows = list(workloads(args.function, direct=args.direct_ccmath_paths or args.list_functions))

    if args.list_functions:
        print("\n".join(sorted({row["symbol"] for row in rows
                                if args.input_profile != "hard" or row["hard_profile"]})))

        return

    if args.output is None:
        parser.error("--output is required")

    if not rows:
        parser.error("No compiler probes for the selected function")

    if args.gcem_include is not None and not (args.gcem_include / "gcem.hpp").is_file():
        parser.error("--gcem-include must point at a directory containing gcem.hpp")

    modes = probe_modes(args.mode, args.input_profile)

    if not modes:
        parser.error("the hard input profile is only available for constant initialization")

    compiler = args.compiler
    compiler_id = compiler_identification(compiler)
    benchmarks = measure(rows, modes, compiler, compiler_id,
                         args.inputs, args.repetitions, args.gcem_include,
                         direct_ccmath_paths=args.direct_ccmath_paths, gcc_builtins=args.gcc_builtins)

    args.output.write_text(json.dumps(benchmarks, indent=2) + "\n", encoding="utf-8")
    variants = sum(len(entries) for entries in benchmarks.values())
    print(f"Reported {variants} compiler probe results with {compiler_id} ({args.repetitions} repetitions)")


if __name__ == "__main__":
    main()

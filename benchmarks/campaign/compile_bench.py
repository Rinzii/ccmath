import argparse
import json
from math import ldexp
import os
from pathlib import Path
from statistics import mean, median, stdev
import subprocess
import sys
from tempfile import TemporaryDirectory
from time import perf_counter_ns


ROOT = Path(__file__).resolve().parents[2]
STANDARD = ROOT / "benchmarks" / "src" / "standard"
sys.path.insert(0, str(STANDARD))
from prepare_corpus import interval
from registry import CPP_TYPES, OPERANDS, load_families


FUNCTIONS = ("ccm::pow", "ccm::sqrt", "ccm::sin", "ccm::cos")
MODES = ("runtime", "constant-init")
PROFILES = ("common", "hard")
PRECISIONS = {"f32": "f", "f64": ""}
FLAGS = ("-std=c++20", "-O3", "-fno-fast-math", "-ffp-contract=off", "-c")
GCEM_COMPILE_REFERENCE = 1.25


def workloads(function):
    for rows in load_families(function=function or "").values():
        for row in rows:
            if row["symbol"] in FUNCTIONS and all(typ in PRECISIONS for typ in row["inputs"]):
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
        call = f"gcem::{symbol}({', '.join(names)})"
    else:
        include = f'#include "ccmath/math/{row["family"]}/{symbol}.hpp"\n\n'
        call = f"ccm::{symbol}({', '.join(names)})"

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


def compile_once(command):
    start = perf_counter_ns()
    subprocess.run(command, check=True)
    return perf_counter_ns() - start


def report(samples, compiler_id, inputs):
    timings = {case: mean(times) for case, times in samples.items()}

    benchmarks = {}
    for (name, implementation), elapsed in timings.items():
        if implementation == "gcem":
            baseline = timings[name, "ccmath"]
            ratio = elapsed / baseline
            status = "within" if ratio <= GCEM_COMPILE_REFERENCE else "above"
            print(f"{name} GCEM: {elapsed:.0f} ns vs {baseline:.0f} ns "
                  f"for CCMath ({ratio:.3f}x, {status} {GCEM_COMPILE_REFERENCE:.2f}x reference)")

        times = samples[name, implementation]
        latency = {"mean": elapsed, "median": median(times)}
        if len(times) > 1:
            latency["std_dev"] = stdev(times)

        parameters = {"compiler": compiler_id, "inputs": inputs, "implementation": implementation}
        benchmarks.setdefault(name, []).append({
            "parameters": parameters,
            "measures": {"latency": latency},
        })

    return benchmarks


def measure(rows, modes, compiler, compiler_id, inputs, repetitions, gcem_include):
    command_prefix = [compiler, *FLAGS, f"-I{ROOT / 'include'}"]
    if gcem_include is not None:
        command_prefix.append(f"-I{gcem_include}")

    implementations = ("ccmath", "gcem", "control") if gcem_include else ("ccmath", "control")
    with TemporaryDirectory(prefix="ccmath-compile-") as temp:
        directory = Path(temp)
        commands = {}
        for row in rows:
            for mode, profile in modes:
                workload = row["name"] + ("_hard" if profile == "hard" else "")
                name = f"compile/{mode}/{workload}"
                for implementation in implementations:
                    source = directory / f"{workload}-{mode}-{implementation}.cpp"
                    source.write_text(render_source(row, mode, inputs, implementation, profile), encoding="utf-8")
                    commands[name, implementation] = [*command_prefix, str(source), "-o", str(source.with_suffix(".o"))]

        samples = {case: [] for case in commands}
        for index in range(repetitions + 1):
            cases = list(samples if index % 2 == 0 else reversed(samples))
            for case in cases:
                try:
                    elapsed = compile_once(commands[case])
                except subprocess.CalledProcessError:
                    name, implementation = case
                    if implementation != "gcem":
                        raise

                    print(f"{name} GCEM omitted: the compiler could not build the probe")
                    del samples[case]
                    continue

                if index > 0:
                    samples[case].append(elapsed)

    return report(samples, compiler_id, inputs)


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
    parser.add_argument("--function", choices=FUNCTIONS)
    parser.add_argument("--mode", choices=("all", *MODES), default="all")
    parser.add_argument("--input-profile", choices=("all", *PROFILES), default="all")
    parser.add_argument("--inputs", type=positive_int, default=64)
    parser.add_argument("--repetitions", type=positive_int, default=3)
    parser.add_argument("--gcem-include", type=Path, help="Compare GCEM and CCMath for both compile modes.")
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()

    if args.gcem_include is not None and not (args.gcem_include / "gcem.hpp").is_file():
        parser.error("--gcem-include must point at a directory containing gcem.hpp")

    modes = probe_modes(args.mode, args.input_profile)
    if not modes:
        parser.error("the hard input profile is only available for constant initialization")

    compiler = args.compiler
    compiler_id = compiler_identification(compiler)
    benchmarks = measure(workloads(args.function), modes, compiler, compiler_id,
                         args.inputs, args.repetitions, args.gcem_include)

    args.output.write_text(json.dumps(benchmarks, indent=2) + "\n", encoding="utf-8")
    variants = sum(len(entries) for entries in benchmarks.values())
    print(f"Reported {variants} compiler probe results with {compiler_id} ({args.repetitions} repetitions)")


if __name__ == "__main__":
    main()

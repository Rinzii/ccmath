import argparse
import json
import os
from pathlib import Path
from statistics import mean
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
PRECISIONS = {"f32": "f", "f64": ""}
FLAGS = ("-std=c++20", "-O3", "-fno-fast-math", "-ffp-contract=off", "-c")
GCEM_COMPILE_LIMIT = 1.25


def workloads(function):
    for rows in load_families(function=function or "").values():
        for row in rows:
            if row["symbol"] in FUNCTIONS and all(typ in PRECISIONS for typ in row["inputs"]):
                yield row


def literal_row(row, index, count):
    literals = []
    for axis, (typ, domain) in enumerate(zip(row["inputs"], row["domains"])):
        lo, hi = interval(domain)
        position = ((index + axis * (count // 3)) % count + 0.5) / count
        literals.append((lo + (hi - lo) * position).hex() + PRECISIONS[typ])

    return "Input{" + ", ".join(literals) + "}"


def render_source(row, mode, count, implementation="ccmath"):
    names = OPERANDS[:len(row["inputs"])]
    fields = "\n".join(f"    {CPP_TYPES[typ]} {name};" for name, typ in zip(names, row["inputs"]))
    result = CPP_TYPES[row["outputs"][0]]
    symbol = row["symbol"].removeprefix("ccm::")
    if implementation == "gcem":
        header = "gcem.hpp"
        namespace = "gcem"
    else:
        header = f"ccmath/math/{row['family']}/{symbol}.hpp"
        namespace = "ccm"

    call = f"{namespace}::{symbol}({', '.join(names)})"
    common = f"""#include "{header}"

#include <array>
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

    initializers = "\n".join(f"constexpr auto result_{index} = evaluate({literal_row(row, index, count)});"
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
            retained = ratio <= GCEM_COMPILE_LIMIT
            status = "retained" if retained else "omitted"
            print(f"{name} GCEM: {elapsed:.0f} ns vs {baseline:.0f} ns "
                  f"for CCMath ({ratio:.3f}x, {status}, limit {GCEM_COMPILE_LIMIT:.2f}x)")

            if not retained:
                continue

        parameters = {"compiler": compiler_id, "inputs": inputs, "implementation": implementation}
        benchmarks.setdefault(name, []).append({
            "parameters": parameters,
            "measures": {"latency": {"mean": elapsed}},
        })

    return benchmarks


def measure(rows, modes, compiler, compiler_id, inputs, repetitions, gcem_include):
    command_prefix = [compiler, *FLAGS, f"-I{ROOT / 'include'}"]
    if gcem_include is not None:
        command_prefix.append(f"-I{gcem_include}")

    with TemporaryDirectory(prefix="ccmath-compile-") as temp:
        directory = Path(temp)
        commands = {}
        for row in rows:
            for mode in modes:
                name = f"compile/{mode}/{row['name']}"
                implementations = ("ccmath", "gcem") if mode == "constant-init" and gcem_include else ("ccmath",)
                for implementation in implementations:
                    source = directory / f"{row['name']}-{mode}-{implementation}.cpp"
                    source.write_text(render_source(row, mode, inputs, implementation), encoding="utf-8")
                    commands[name, implementation] = [*command_prefix, str(source), "-o", str(source.with_suffix(".o"))]

        samples = {case: [] for case in commands}
        for command in commands.values():
            compile_once(command)

        for index in range(repetitions):
            cases = commands if index % 2 == 0 else reversed(commands)
            for case in cases:
                samples[case].append(compile_once(commands[case]))

    return report(samples, compiler_id, inputs)


def positive_int(text):
    value = int(text)
    if value <= 0:
        raise argparse.ArgumentTypeError("Enter a positive integer")

    return value


def main():
    parser = argparse.ArgumentParser(description="Measure elapsed compiler time for runtime and constant initialization probes.")
    parser.add_argument("--compiler", default=os.environ.get("CXX", "c++"))
    parser.add_argument("--function", choices=FUNCTIONS)
    parser.add_argument("--mode", choices=("all", *MODES), default="all")
    parser.add_argument("--inputs", type=positive_int, default=64)
    parser.add_argument("--repetitions", type=positive_int, default=3)
    parser.add_argument("--gcem-include", type=Path, help="Screen GCEM against CCMath for constant initialization.")
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()

    if args.gcem_include is not None and not (args.gcem_include / "gcem.hpp").is_file():
        parser.error("--gcem-include must point at a directory containing gcem.hpp")

    compiler = args.compiler
    version = subprocess.check_output([compiler, "-dumpfullversion", "-dumpversion"], text=True).strip()
    compiler_id = f"{Path(compiler).name} {version}"
    modes = MODES if args.mode == "all" else (args.mode,)
    benchmarks = measure(workloads(args.function), modes, compiler, compiler_id,
                         args.inputs, args.repetitions, args.gcem_include)

    args.output.write_text(json.dumps(benchmarks, indent=2) + "\n", encoding="utf-8")
    variants = sum(len(entries) for entries in benchmarks.values())
    print(f"Reported {variants} compiler probe results with {compiler_id} ({args.repetitions} repetitions)")


if __name__ == "__main__":
    main()

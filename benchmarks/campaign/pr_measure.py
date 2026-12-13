import hashlib
import json
import math
import os
import subprocess
from collections import Counter
from dataclasses import dataclass
from pathlib import Path
from statistics import mean, median
from tempfile import TemporaryDirectory

from environment import sha256
from function_labels import function_label
from run import verify_block


@dataclass(frozen=True)
class Case:
    name: str
    symbol: str
    workload: str
    precision: str
    inputs: tuple
    outputs: tuple
    channels: tuple
    operation: str
    encoding: str
    batch: int
    path: Path


def describe(binary, symbols, environment):
    if not symbols:
        return {}, {}

    if binary is None:
        raise ValueError("Missing native benchmark executable for selected public functions")

    process = subprocess.run([binary, "--describe"], env=environment, stdout=subprocess.PIPE, check=True)
    model = json.loads(process.stdout)
    if model["timing_backend"] != "google_benchmark" or model["rounding"] != "nearest" or model["ftz"] or model["daz"]:
        raise ValueError("PR measurements require native round-to-nearest timing with gradual underflow")

    context = {key: str(model[key]).lower() if model[key] is not None else "null"
               for key in ("timing_backend", "rounding", "ftz", "daz")}
    candidates = {}
    corpus = Path(model["corpus_directory"]).resolve(strict=True)
    for row in model["cases"]:
        symbol = row["symbol"]
        if symbol not in symbols or row["variant"] != "ccmath_public" or not row["workload"].endswith("_ordinary"):
            continue

        precision, workload, name = row["precision"], row["workload"], row["name"]
        if not precision.isidentifier() or not workload.isidentifier() or name != f"standard/{precision}/{workload}/ccmath_public/real_time":
            raise ValueError(f"Invalid native case ID for {symbol}: {name}")

        if name in candidates:
            raise ValueError(f"Duplicate native case ID for {symbol}: {name}")

        path = Path(row["input_file"]).resolve(strict=True)
        batch = row.get("batch_size", model["batch_size"])
        if path != (corpus / f"{precision}_{workload}.bin").resolve() or type(batch) is not int or batch < 1:
            raise ValueError(f"Invalid corpus metadata for {name}")

        inputs, outputs, channels = tuple(row["input_types"]), tuple(row["output_types"]), tuple(row["channels"])
        if not inputs or not outputs or len(outputs) != len(channels) or path.stat().st_size != batch * sum(model["wire_bytes"][t] for t in inputs):
            raise ValueError(f"Invalid typed corpus or file size for {name}")

        encoding = {"wire_bytes": {t: model["wire_bytes"][t] for t in inputs + outputs}}
        if "ld" in inputs + outputs:
            encoding["long_double"] = model["long_double"]

        if row["operation"] == "nan":
            encoding["tokens"] = model["tokens"]

        if row["operation"] == "fpclassify":
            encoding["fp_constants"] = model["fp_constants"]

        candidates[name] = Case(name, symbol, workload, precision, inputs, outputs, channels, row["operation"],
                                json.dumps(encoding, sort_keys=True), batch, path)

    missing = sorted(set(symbols) - {case.symbol for case in candidates.values()})
    if missing:
        raise ValueError(f"No ordinary CCMath case for selected functions: {', '.join(missing)}")

    return candidates, context


def sample(binary, cases, context, environment, directory, block, plan, modes):
    names = [case.name for case in cases]
    order = directory / "order"
    order.write_text("\n".join(names) + "\n", encoding="utf-8")
    output = directory / "observations.json"
    subprocess.run([binary, "--benchmark_min_time=0.02s", "--benchmark_min_warmup_time=0.005",
                    "--benchmark_repetitions=1", "--benchmark_enable_random_interleaving=false",
                    "--benchmark_report_aggregates_only=false", "--benchmark_out_format=json", f"--benchmark_out={output}",
                    f"--benchmark_context=plan_sha256={plan},block_id={block}"],
                   env={**environment, "CCMATH_BENCHMARK_ORDER": str(order)}, stdout=subprocess.DEVNULL, check=True)
    document = verify_block(output, names, block, plan, context, library_build_types=modes)
    rows = document["benchmarks"]
    if len(rows) != len(names):
        raise ValueError("Unexpected observations in PR benchmark output")

    factors = {"ns": 1, "us": 1000, "ms": 1_000_000, "s": 1_000_000_000}
    values = {}
    for case, row in zip(cases, rows):
        elapsed = row["real_time"] * factors[row["time_unit"]] / case.batch
        if not math.isfinite(elapsed) or elapsed <= 0:
            raise ValueError(f"Invalid per-result timing for {case.name}")

        if not math.isclose(row["items_per_second"] * elapsed, 1e9, rel_tol=1e-4):
            raise ValueError(f"Throughput and actual batch size disagree for {case.name}")

        values[case.name] = elapsed

    return values, document["context"]["library_build_type"]


def measurement_order(shared, chosen):
    names = sorted(shared)
    if names:
        for block in range(1, 4):
            first, second = (0, 1) if block % 2 else (1, 0)
            for side in (first, second):
                yield block, side, names
            for side in (second, first):
                yield block, side, names[::-1]

    for side, cases in enumerate(chosen):
        unpaired = sorted(cases.keys() - shared)
        if unpaired:
            for block in range(1, 4):
                yield block, side, unpaired if block % 2 else unpaired[::-1]


def measure(base_binary, pr_binary, base_symbols, pr_symbols):
    if not base_symbols and not pr_symbols:
        return "No affected public functions to measure.\n"

    binaries = (base_binary, pr_binary)
    environment = {k: v for k, v in os.environ.items() if not k.startswith("BENCHMARK_") and k != "CCMATH_BENCHMARK_ORDER"}
    base, base_context = describe(base_binary, base_symbols, environment)
    pr, pr_context = describe(pr_binary, pr_symbols, environment)
    if base and pr and base_context != pr_context:
        raise ValueError("Floating-point environments differ between revisions")

    chosen = (base, pr)
    hashes = {case.path: sha256(case.path) for side in chosen for case in side.values()}
    shared = base.keys() & pr.keys()
    for name in shared:
        left, right = base[name], pr[name]
        if (left.symbol, left.inputs, left.outputs, left.channels, left.operation, left.encoding, left.batch) != (
                right.symbol, right.inputs, right.outputs, right.channels, right.operation, right.encoding, right.batch):
            raise ValueError(f"Typed signature or batch size differs between revisions for {name}")

        if hashes[left.path] != hashes[right.path]:
            raise ValueError(f"Different corpus bytes for {name}")

    plan = hashlib.sha256(json.dumps([[(c.name, hashes[c.path]) for c in side.values()] for side in chosen]).encode()).hexdigest()
    observations = [{name: [[], [], []] for name in side} for side in chosen]
    modes = ("release", "debug")
    with TemporaryDirectory(prefix="ccmath-pr-measure-") as temporary:
        for index, (block, side, names) in enumerate(measurement_order(shared, chosen)):
            cases = [chosen[side][name] for name in names]
            directory = Path(temporary) / str(index)
            directory.mkdir()
            if any(sha256(case.path) != hashes[case.path] for case in cases):
                raise ValueError("Benchmark input corpus changed during measurement")

            values, mode = sample(binaries[side], cases, (base_context, pr_context)[side], environment, directory, block, plan, modes)
            modes = (mode,)
            for name, value in values.items():
                observations[side][name][block - 1].append(value)

    if any(sha256(path) != digest for path, digest in hashes.items()):
        raise ValueError("Benchmark input corpus changed during measurement")

    lines = ["PR time change shows the median and range of three paired wall-clock changes. Each pair averages both execution orders. Positive means slower.",
             "", "| Public function | Main median (ns/result) | PR median (ns/result) | PR time change | Observed range |", "|---|---:|---:|---:|---:|"]
    if modes == ("debug",):
        lines[0] += " Google Benchmark reports a debug library build."

    rows = {**base, **pr}
    labels = {name: function_label(case.symbol, case.workload, case.inputs, case.outputs) for name, case in rows.items()}
    counts = Counter(labels.values())
    for name, case in sorted(rows.items(), key=lambda pair: (pair[1].symbol, pair[0])):
        a = [mean(block) for block in observations[0].get(name, [])]
        b = [mean(block) for block in observations[1].get(name, [])]
        if a and b:
            deltas = [(y / x - 1) * 100 for x, y in zip(a, b)]
            if not all(math.isfinite(delta) for delta in deltas):
                raise ValueError(f"Nonfinite paired change for {name}")

            change = f"{median(deltas):+.2f}%"
            spread = f"{min(deltas):+.2f}% to {max(deltas):+.2f}%"
        else:
            change = "PR only" if b else "Main only"
            spread = "n/a"

        main_time = f"{median(a):.5g}" if a else "n/a"
        pr_time = f"{median(b):.5g}" if b else "n/a"
        label = labels[name]
        if counts[label] > 1:
            label += " [" + case.workload.removesuffix("_ordinary") + "]"

        lines.append(f"| `{label}` | {main_time} | {pr_time} | {change} | {spread} |")

    return "\n".join(lines) + "\n"

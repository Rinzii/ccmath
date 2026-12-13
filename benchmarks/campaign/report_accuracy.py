import argparse
import base64
import hashlib
import json
from collections import Counter
from itertools import groupby
from pathlib import Path
from textwrap import fill
import zlib

import gmpy2

from accuracy_math import evaluate_with
from accuracy_types import BinaryFormat, wire_format


SAMPLES = {"ordinary": "Common", "hard": "Hard"}
FINITE = {"normal", "subnormal", "zero"}
LABELS = {
    "ccmath_generic": "CCMath Generic (constant)",
    "glibc_libm": "GNU libm",
    "intel_libm": "Intel DPC++ LibM",
    "amd_libm": "AMD LibM",
    "arm_libm": "Arm Optimized Routines",
    "llvm_libc": "LLVM libc",
    "openlibm": "OpenLibm",
    "musl": "musl",
    "core_math": "CORE-MATH",
    "boost_math": "Boost.Math",
    "gcem": "GCEM",
}
TYPES = {"f32": "float", "f64": "double", "ld": "long double", "i32": "int32_t"}
GENERIC = "ccmath_generic"
EXCLUDED = {"mpfr", "ccmath_public", "ccmath_builtin"}
FAMILIES = {
    "basic": "Basic operations",
    "expo": "Exponentials and logarithms",
    "fmanip": "Floating-point manipulation",
    "nearest": "Rounding",
    "power": "Powers and roots",
    "trig": "Trigonometry",
}
MPFR_OPERATIONS = {
    "acos", "acosh", "asin", "asinh", "atan", "atan2", "atanh", "cbrt", "copysign", "cos",
    "cosh", "exp", "exp2", "expm1", "floor", "fmod", "hypot", "log", "log10", "log1p", "log2",
    "pow", "sin", "sinh", "sqrt", "tan", "tanh", "trunc",
}


def workload_key(case):
    return case["function"], case["workload"].rsplit("_", 1)[0], case["precision"], case["channel"]


def read_planes(directory, name, formats, count):
    if Path(name).name != name:
        raise ValueError(f"not a dump basename: {name}")

    path = directory / name
    if path.resolve().parent != directory:
        raise ValueError(f"dump file points outside the dump: {name}")

    contents = path.read_bytes()
    if len(contents) != count * sum(fmt.size for fmt in formats):
        raise ValueError(f"wrong byte count in {name}")

    planes = []
    start = 0
    for fmt in formats:
        end = start + count * fmt.size
        planes.append(fmt.words(contents[start:end]))
        start = end

    return planes, hashlib.sha256(contents).hexdigest()


def prepare_output(fmt, words):
    encoded = []
    for word in words:
        category = fmt.category(word)
        encoded.append((word, category, fmt.rank(word) if category in FINITE else None))

    return encoded


def percentile_99(distances, size):
    remaining = (99 * size + 99) // 100
    for distance in sorted(distances):
        remaining -= distances[distance]
        if remaining <= 0:
            return distance

    return None


def measure_pair(left, right, input_planes, input_formats, fmt):
    distances = Counter()
    nonfinite = Counter()
    signed_zero = noncanonical = 0
    maximum = -1
    worst = None
    for index, (one, two) in enumerate(zip(left, right, strict=True)):
        one_bits, one_class, one_rank = one
        two_bits, two_class, two_rank = two
        if one_class == "noncanonical" or two_class == "noncanonical":
            noncanonical += 1

        if one_rank is None or two_rank is None:
            if one_class != two_class:
                nonfinite[one_class, two_class] += 1

            continue

        if one_class == two_class == "zero" and one_bits != two_bits:
            signed_zero += 1

        separation = abs(one_rank - two_rank)
        distances[separation] += 1
        if separation > maximum:
            maximum = separation
            if separation:
                worst = {
                    "index": index,
                    "inputs": [input_fmt.hex(plane[index])
                               for input_fmt, plane in zip(input_formats, input_planes, strict=True)],
                    "left": fmt.hex(one_bits),
                    "right": fmt.hex(two_bits),
                }

    finite = sum(distances.values())
    one_ulp = distances[1]
    two_to_fifteen_ulps = sum(distances[distance] for distance in range(2, 16))
    return {
        "finite_pairs": finite,
        "p99_ulp": percentile_99(distances, finite),
        "max_ulp": maximum if maximum >= 0 else None,
        "exact_bits_except_zero_sign": distances[0],
        "signed_zero_mismatches": signed_zero,
        "nonfinite_class_mismatches": sum(nonfinite.values()),
        "nonfinite_class_changes": [{"left": one, "right": two, "count": n}
                                    for (one, two), n in sorted(nonfinite.items())],
        "noncanonical_pairs": noncanonical,
        "worst_finite_pair": worst,
        "ulp_distance_counts": {
            "1": one_ulp,
            "2-15": two_to_fifteen_ulps,
            "16+": finite - distances[0] - one_ulp - two_to_fifteen_ulps,
        },
    }


def provider_order(name):
    return name != GENERIC, LABELS.get(name, name), name


def eligible(row, profile):
    sample = row["workload"].rsplit("_", 1)[-1]
    floats = {"f32", "f64", "ld"}
    return (sample in SAMPLES and (profile is None or sample == profile)
            and row["operation"] in MPFR_OPERATIONS
            and set(row["input_types"]) <= floats | {"i32"}
            and bool(set(row["output_types"]) & floats))


def mpfr_reference(operation, inputs, planes, output):
    bounds = []
    for precision in (160, 320, 640, 1280, 2560):
        pair = []
        for direction in (gmpy2.RoundDown, gmpy2.RoundUp):
            context = gmpy2.context(precision=precision, round=direction,
                                    emin=gmpy2.get_emin_min(), emax=gmpy2.get_emax_max())
            pair.append(evaluate_with(operation, context, output, {}))
        bounds.append((precision, *pair))

    operand_precision = max(fmt.precision if isinstance(fmt, BinaryFormat) else fmt.size * 8 for fmt in inputs)
    with gmpy2.context(precision=operand_precision):
        operands = [tuple(gmpy2.mpfr(fmt.value(bits)) for fmt, bits in zip(inputs, row, strict=True))
                    for row in zip(*planes, strict=True)]

    words = []
    precision_counts = Counter()
    with output.context():
        for index, row in enumerate(operands):
            for precision, lower, upper in bounds:
                lo, hi = lower(*row), upper(*row)
                if lo.is_nan() and hi.is_nan():
                    lo = hi = gmpy2.nan()
                first = output.bits(gmpy2.mpfr(lo))
                last = output.bits(gmpy2.mpfr(hi))
                if first == last:
                    words.append(first)
                    precision_counts[precision] += 1
                    break
            else:
                raise ValueError(f"MPFR did not certify {operation} rounding at input {index}")
    return words, dict(precision_counts)


def analyze(dump, profile=None):
    directory = dump.resolve()
    manifest_bytes = (directory / "manifest.json").read_bytes()
    manifest = json.loads(manifest_bytes)
    if manifest["rounding"] != "nearest" or manifest["ftz"] is True or manifest["daz"] is True:
        raise ValueError("the dump did not use round-to-nearest with gradual underflow")

    cases = []
    skipped_channels = []
    seen = set()
    for dataset in manifest["datasets"]:
        workload = dataset["workload"]
        sample = workload.rsplit("_", 1)[-1]
        symbol = dataset["symbol"]
        if not eligible(dataset, profile):
            continue

        precision = dataset["precision"]
        if (precision, workload) in seen:
            raise ValueError(f"duplicate dataset: {precision}/{workload}")

        seen.add((precision, workload))
        count = dataset["count"]
        input_types = dataset["input_types"]
        output_types = dataset["output_types"]
        output_planes = dataset["output_planes"]
        if GENERIC not in output_planes:
            continue

        names = sorted(output_planes.keys() - EXCLUDED, key=provider_order)
        if count < 1 or not names or len(input_types) != dataset["arity"]:
            raise ValueError(f"invalid dataset: {precision}/{workload}")

        if any(len(output_planes[name]) != len(output_types) for name in names):
            raise ValueError(f"wrong output channel count: {precision}/{workload}")

        inputs = [wire_format(name, manifest) for name in input_types]
        input_planes, input_hash = read_planes(directory, dataset["inputs"], inputs, count)
        for index, (channel, output_type) in enumerate(zip(dataset["channels"], output_types, strict=True)):
            context = {
                "function": symbol, "operation": dataset["operation"], "precision": precision,
                "family": dataset.get("family", dataset["operation"]),
                "workload": workload, "sample_class": sample, "input_types": input_types,
                "output_type": output_type, "channel": channel, "count": count,
            }

            fmt = wire_format(output_type, manifest)
            if not isinstance(fmt, BinaryFormat):
                skipped_channels.append(context)
                continue

            output = {}
            providers = []
            for name in names:
                filename = output_planes[name][index]
                (words,), digest = read_planes(directory, filename, [fmt], count)
                output[name] = prepare_output(fmt, words)
                provider = {"id": name, "label": LABELS.get(name, name), "output_sha256": digest}
                details = dataset.get("references", {}).get(name, {})
                for field in ("function", "library"):
                    if field in details:
                        provider[field] = details[field]

                providers.append(provider)

            reference_words, precision_counts = mpfr_reference(context["operation"], inputs, input_planes, fmt)
            reference_output = prepare_output(fmt, reference_words)
            reference_bytes = b"".join(word.to_bytes(fmt.size, "little") for word in reference_words)
            context["reference"] = {"output_sha256": hashlib.sha256(reference_bytes).hexdigest(),
                                    "certified_inputs_by_mpfr_precision": precision_counts}
            pairs = [{"left": "mpfr", "right": name,
                      **measure_pair(reference_output, output[name], input_planes, inputs, fmt)}
                     for name in names]

            cases.append({**context, "input_sha256": input_hash, "providers": providers, "pairs": pairs})

    if not cases:
        raise ValueError("the selection contains no measured floating-point channels")

    cases.sort(key=lambda case: (workload_key(case), case["sample_class"] == "hard"))
    return {
        "dump_manifest_sha256": hashlib.sha256(manifest_bytes).hexdigest(),
        "environment": {name: manifest[name] for name in ("rounding", "ftz", "daz")},
        "cases": cases,
        "non_floating_channels": skipped_channels,
        "reference": {
            "id": "mpfr",
            "version": gmpy2.mpfr_version(),
            "binding": f"gmpy2 {gmpy2.version()}",
            "rounding": "IEEE round-to-nearest, ties to even, with subnormals",
            "verification": "Directed MPFR bounds agree after rounding to the registered output format",
        },
    }


def distance_label(ulp):
    if ulp < 10000:
        return str(ulp)
    mantissa, exponent = f"{ulp:.2e}".split("e")
    return f"{mantissa}e{int(exponent)}"


def benchmark_matrix(report, cases, family_label, part, parts):
    import matplotlib.pyplot as plt
    from matplotlib.colors import PowerNorm
    from matplotlib.patches import Patch
    import numpy as np

    peers = sorted({provider["id"] for case in cases for provider in case["providers"]} - EXCLUDED, key=provider_order)
    missing = "#dce2e7"
    palette = plt.get_cmap("YlOrRd").with_extremes(bad=missing)
    scale = PowerNorm(gamma=.35, vmin=0, vmax=100)
    note_space = .46
    width = max(9.5, 3.4 + 1.22 * len(peers))
    height = max(4.6, 3.1 + .65 * len(cases)) + note_space
    figure, axis = plt.subplots(figsize=(width, height))
    figure.subplots_adjust(left=2.55 / width, right=1 - .5 / width,
                           bottom=(1.45 + note_space) / height, top=1 - 1.85 / height)
    axis.spines[:].set_visible(False)
    axis.tick_params(which="both", length=0, pad=7)
    axis.xaxis.tick_top()

    suffix = f" ({part}/{parts})" if parts > 1 else ""
    title = f"{family_label}{suffix}"
    figure.text(.04, 1 - .48 / height, title, fontsize=21, color="#172739")
    counts = {case["count"] for case in cases}
    detail = f"{next(iter(counts)):,} inputs per row" if len(counts) == 1 else "Input counts shown by row"
    subtitle = f'{report["reference"]["version"]} (nearest-even) | {detail} | Lower is better'
    figure.text(.04, 1 - .78 / height, subtitle, fontsize=10, color="#425568")
    figure.text(.04, 1 - 1.06 / height, "P99 / max ULP", fontsize=9, color="#425568")
    figure.text(.04, .23 / height, fill(report["source"], width=120), fontsize=8, color="#425568")
    figure.text(.04, .83 / height, "0 matches rounded MPFR | 1 practical target | 2+ review",
                fontsize=8, color="#425568")
    figure.text(.04, .65 / height, "sqrt targets 0. Color includes nonfinite class mismatches.",
                fontsize=8, color="#425568")

    values = np.full((len(cases), len(peers)), np.nan)
    rows = []
    for y, case in enumerate(cases):
        args = ", ".join(TYPES.get(name, name) for name in case["input_types"])
        row = f'{case["function"]}({args})'
        if case["channel"] != "value":
            row += f' | {case["channel"]}'

        row += f'\n{SAMPLES[case["sample_class"]]} inputs'
        if len(counts) != 1:
            row += f' | {case["count"]:,}'

        rows.append(row)
        comparisons = {pair["right"]: pair for pair in case["pairs"]}
        threshold = 1 if case["operation"] == "sqrt" else 2
        for x, peer in enumerate(peers):
            if peer not in comparisons:
                continue
            pair = comparisons[peer]
            p99, maximum = pair["p99_ulp"], pair["max_ulp"]
            bins = pair["ulp_distance_counts"]
            large = bins["2-15"] + bins["16+"]
            if threshold == 1:
                large += bins["1"]
            mismatches = pair["nonfinite_class_mismatches"]
            rate = 100 * (large + mismatches) / case["count"]
            values[y, x] = rate
            distance = "n/a" if p99 is None else f"{distance_label(p99)} / {distance_label(maximum)}"
            details = [distance]
            if large:
                details.append(f"{large:,} at {threshold}+ ULP")
            if mismatches:
                details.append(f"{mismatches:,} nonfinite")
            if pair["signed_zero_mismatches"]:
                details.append(f'{pair["signed_zero_mismatches"]:,} zero-sign differences')
            rgb = np.array(palette(scale(rate))[:3])
            linear = np.where(rgb <= .04045, rgb / 12.92, ((rgb + .055) / 1.055) ** 2.4)
            luminance = linear @ [.2126, .7152, .0722]
            color = "white" if luminance < .179 else "black"
            axis.text(x, y, "\n".join(details), ha="center", va="center", color=color, fontsize=8)

    image = axis.imshow(values, aspect="auto", interpolation="nearest", cmap=palette, norm=scale)
    labels = ["Intel DPC++\nCompiler LibM" if peer == "intel_libm"
              else fill(LABELS.get(peer, peer), width=15) for peer in peers]
    axis.set_xticks(range(len(peers)), labels, fontsize=9)
    for tick, peer in zip(axis.get_xticklabels(), peers, strict=True):
        if peer == GENERIC:
            tick.set_fontweight("bold")

    axis.set_yticks(range(len(cases)), rows, fontsize=9)
    axis.set_xticks(np.arange(len(peers) + 1) - .5, minor=True)
    axis.set_yticks(np.arange(len(cases) + 1) - .5, minor=True)
    axis.grid(which="minor", color="white", linewidth=1)
    ticks = [0, 25, 50, 75, 100]
    bar_axis = figure.add_axes([2.55 / width, (.97 + note_space) / height, 3.6 / width, .15 / height])
    legend = figure.colorbar(image, cax=bar_axis, orientation="horizontal", ticks=ticks)
    legend.set_ticklabels([f"{tick}%" for tick in ticks])
    legend.outline.set_visible(False)
    legend.ax.tick_params(length=0, labelsize=8)
    legend.set_label("Inputs outside target", fontsize=8)
    if np.isnan(values).any():
        figure.legend(handles=[Patch(facecolor=missing, label="Unmeasured")], loc="lower left",
                      bbox_to_anchor=(6.65 / width, (.86 + note_space) / height), frameon=False, fontsize=8)
    return figure


def render(report, output):
    import matplotlib

    matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    families = {}
    for case in report["cases"]:
        if any(provider["id"] == GENERIC for provider in case["providers"]):
            families.setdefault(case["family"], []).append(case)

    if not families:
        return [], {}

    directory = output / "accuracy"
    directory.mkdir()
    index = {}
    charts = []
    for family, cases in families.items():
        family_label = FAMILIES.get(family, family.capitalize())
        slug = "".join(char if char.isalnum() else "-" for char in family_label.lower())
        for case in cases:
            index[case["function"].removeprefix("ccm::")] = f"[{family_label}](#{slug})"

        charts.append(f"### {family_label}")

        ordered = sorted(cases, key=lambda case: (workload_key(case), case["sample_class"] == "hard"))
        workloads = [list(rows) for _, rows in groupby(ordered, key=workload_key)]
        parts = (len(workloads) + 3) // 4
        for start in range(0, len(workloads), 4):
            rows = [case for workload in workloads[start:start + 4] for case in workload]
            part = start // 4 + 1
            figure = benchmark_matrix(report, rows, family_label, part, parts)
            filename = f"{slug}-{part}.png"
            figure.savefig(directory / filename, dpi=150)
            plt.close(figure)

            names = ", ".join(dict.fromkeys(case["function"] for case in rows))
            charts.append(f"![P99 and maximum ULP error for {names}](accuracy/{filename})")

        charts.append("[Back to top](#ccmath-benchmarks)")

    return ["## MPFR accuracy", *charts], index


def main():
    parser = argparse.ArgumentParser(description="Measure ULP differences from a directed MPFR reference on Bencher")
    parser.add_argument("dump", nargs="?", type=Path)
    parser.add_argument("--profile", choices=tuple(SAMPLES))
    parser.add_argument("--bencher-output", type=Path)
    parser.add_argument("--eligible", type=Path)
    args = parser.parse_args()
    if args.eligible:
        cases = json.loads(args.eligible.read_text())["cases"]
        if not isinstance(cases, list):
            raise ValueError("The benchmark registration cases must be a list")
        print("true" if any(row["variant"] == GENERIC and eligible(row, args.profile) for row in cases) else "false")
        return 0
    if args.dump is None or args.bencher_output is None:
        parser.error("Specify a benchmark dump and --bencher-output")

    report = analyze(args.dump, profile=args.profile)
    counts = {}
    for case in report["cases"]:
        name = f"accuracy/{case['sample_class']}/{case['workload']}/{case['channel']}"
        counts[name] = [{"measures": {"input-count": {"value": case["count"]}}}]

    args.bencher_output.write_text(json.dumps(counts))
    packed = zlib.compress(json.dumps(report, separators=(",", ":")).encode(), level=9)
    print("CCMath accuracy: " + base64.b64encode(packed).decode())


if __name__ == "__main__":
    raise SystemExit(main())

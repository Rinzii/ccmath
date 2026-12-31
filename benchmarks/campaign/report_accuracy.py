import argparse
import hashlib
import json
from collections import Counter
from itertools import groupby
from pathlib import Path
from textwrap import fill

import gmpy2

from accuracy import reference_description, typed_reference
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
    "llvm_libc": "LLVM libm",
    "openlibm": "OpenLibm",
    "musl": "musl",
    "core_math": "CORE-MATH",
    "boost_math": "Boost.Math",
    "gcem": "GCEM",
}
TYPES = {"f32": "float", "f64": "double", "ld": "long double", "i32": "int32_t"}
GENERIC = "ccmath_generic"
EXCLUDED = {"mpfr", "ccmath_public", "ccmath_builtin", "std"}
FAMILIES = {
    "basic": "Basic operations",
    "expo": "Exponentials and logarithms",
    "fmanip": "Floating-point manipulation",
    "hyper": "Hyperbolic functions",
    "nearest": "Rounding",
    "power": "Powers and roots",
    "trig": "Trigonometry",
}
MPFR_OPERATIONS = {
    "acos", "acosh", "asin", "asinh", "atan", "atan2", "atanh", "cbrt", "copysign", "cos",
    "cosh", "erf", "erfc", "exp", "exp2", "expm1", "floor", "fmod", "hypot", "log", "log10", "log1p", "log2",
    "pow", "sin", "sinh", "sqrt", "tan", "tanh", "trunc",
}
TARGET_OPERATIONS = {
    "abs", "ceil", "fdim", "fma", "fmax", "fmin", "frexp", "hypot3", "ldexp", "lerp", "logb", "modf",
    "nearbyint", "nextafter", "nextdown", "nexttoward", "nextup", "remainder", "remquo", "rint", "round",
    "scalbln", "scalbn",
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


def eligible(row, profile, *, suite=False, all_profiles=False):
    sample = row["workload"].rsplit("_", 1)[-1]
    floats = {"f32", "f64", "ld"}
    operations = MPFR_OPERATIONS | TARGET_OPERATIONS | {"gamma", "lgamma"} if suite else MPFR_OPERATIONS
    measured = sample in SAMPLES or (suite and (all_profiles or sample in ("holdout", "transition", "stratified")))

    return (measured and (profile is None or sample == profile)
            and row["operation"] in operations
            and set(row["input_types"]) <= floats | ({"i32", "long"} if suite else {"i32"})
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


def analyze(dump, profile=None, *, suite=False, all_profiles=False):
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

        if not eligible(dataset, profile, suite=suite, all_profiles=all_profiles):
            continue

        precision = dataset["precision"]

        if (precision, workload) in seen:
            raise ValueError(f"duplicate dataset: {precision}/{workload}")

        seen.add((precision, workload))
        count = dataset["count"]
        input_types = dataset["input_types"]
        output_types = dataset["output_types"]
        output_planes = dataset["output_planes"]

        if not suite and GENERIC not in output_planes:
            continue

        names = sorted(output_planes if suite else output_planes.keys() - EXCLUDED, key=provider_order)

        if count < 1 or not names or len(input_types) != dataset["arity"]:
            raise ValueError(f"invalid dataset: {precision}/{workload}")

        if any(len(output_planes[name]) != len(output_types) for name in names):
            raise ValueError(f"wrong output channel count: {precision}/{workload}")

        inputs = [wire_format(name, manifest) for name in input_types]
        input_planes, input_hash = read_planes(directory, dataset["inputs"], inputs, count)
        outputs = [wire_format(name, manifest) for name in output_types]
        operation = dataset["operation"]
        channels = None

        if operation in TARGET_OPERATIONS:
            channels, _ = typed_reference(operation, input_planes, inputs, outputs, {})

        for index, (channel, output_type) in enumerate(zip(dataset["channels"], output_types, strict=True)):
            context = {
                "function": symbol, "operation": dataset["operation"], "precision": precision,
                "family": dataset.get("family", dataset["operation"]),
                "workload": workload, "sample_class": sample, "input_types": input_types,
                "output_type": output_type, "channel": channel, "count": count,
            }

            fmt = outputs[index]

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

            if channels is None:
                reference_words, precision_counts = mpfr_reference(operation, inputs, input_planes, fmt)
                reference = {"certified_inputs_by_mpfr_precision": precision_counts}
            else:
                reference_words = channels[index]
                reference = {"evaluation": reference_description(operation, inputs, outputs)}

            reference_output = prepare_output(fmt, reference_words)
            reference_bytes = b"".join(word.to_bytes(fmt.size, "little") for word in reference_words)
            context["reference"] = {"output_sha256": hashlib.sha256(reference_bytes).hexdigest(), **reference}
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
            "verification": ("Per-channel target-format evaluation or matching directed MPFR bounds" if suite else
                             "Directed MPFR bounds agree after rounding to the registered output format"),
        },
    }


def distance_label(ulp):
    if ulp < 10000:
        return str(ulp)

    mantissa, exponent = f"{ulp:.2e}".split("e")

    return f"{mantissa}e{int(exponent)}"


def benchmark_matrix(cases, family_label, part, parts):
    import matplotlib.pyplot as plt
    from matplotlib.colors import PowerNorm
    from matplotlib.patches import Patch
    import numpy as np

    peers = sorted({provider["id"] for case in cases for provider in case["providers"]} - EXCLUDED, key=provider_order)
    missing = "#dce2e7"
    palette = plt.get_cmap("YlOrRd").with_extremes(bad=missing)
    scale = PowerNorm(gamma=.35, vmin=0, vmax=100)
    width = max(8, 3.35 + 1.55 * len(peers))
    height = 2.05 + .74 * len(cases)
    figure, axis = plt.subplots(figsize=(width, height))
    figure.subplots_adjust(left=2.95 / width, right=1 - .25 / width,
                           bottom=.84 / height, top=1 - 1.21 / height)
    axis.spines[:].set_visible(False)
    axis.tick_params(which="both", length=0, pad=7)
    axis.xaxis.tick_top()

    suffix = f" ({part}/{parts})" if parts > 1 else ""
    title = f"{family_label}{suffix}"
    figure.text(.04, 1 - .44 / height, title, fontsize=19, color="#172739", weight="bold")
    figure.text(.97, 1 - .42 / height, "Lower is better", ha="right", fontsize=11, color="#425568")
    figure.text(.04, 1 - 1.04 / height, "P99 / max ULP", fontsize=10, color="#425568")
    counts = {case["count"] for case in cases}

    values = np.full((len(cases), len(peers)), np.nan)
    rows = []

    for y, case in enumerate(cases):
        args = ", ".join(TYPES.get(name, name) for name in case["input_types"])
        row = f'{case["function"]}({args})'

        if case["channel"] != "value":
            row += f' | {case["channel"]}'

        row = fill(row, width=29, break_long_words=False)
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
                details.append(f'{pair["signed_zero_mismatches"]:,} zero signs')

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
    bar_axis = figure.add_axes([2.95 / width, .53 / height, 3.1 / width, .13 / height])
    legend = figure.colorbar(image, cax=bar_axis, orientation="horizontal", ticks=ticks)
    legend.set_ticklabels([f"{tick}%" for tick in ticks])
    legend.outline.set_visible(False)
    legend.ax.tick_params(length=0, labelsize=8)
    legend.set_label("Inputs outside target", fontsize=8)

    if np.isnan(values).any():
        figure.legend(handles=[Patch(facecolor=missing, label="Unmeasured")], loc="lower left",
                      bbox_to_anchor=(6.25 / width, .46 / height), frameon=False, fontsize=8)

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
            figure = benchmark_matrix(rows, family_label, part, parts)
            filename = f"{slug}-{part}.png"
            figure.savefig(directory / filename, dpi=150)
            plt.close(figure)

            names = ", ".join(dict.fromkeys(case["function"] for case in rows))
            charts.append(f"![P99 and maximum ULP error for {names}](accuracy/{filename})")

        charts.append("[Back to top](#ccmath-benchmarks)")

    return ["## MPFR accuracy", *charts], index


def main():
    parser = argparse.ArgumentParser(description="Compare a benchmark dump with directed MPFR bounds.")
    parser.add_argument("dump", nargs="?", type=Path)
    parser.add_argument("--profile", choices=tuple(SAMPLES))
    parser.add_argument("--output", type=Path)
    parser.add_argument("--eligible", type=Path)
    args = parser.parse_args()

    if args.eligible:
        cases = json.loads(args.eligible.read_text())["cases"]

        if not isinstance(cases, list):
            raise ValueError("The benchmark registration cases must be a list")

        print("true" if any(row["variant"] == GENERIC and eligible(row, args.profile) for row in cases) else "false")

        return 0

    if args.dump is None or args.output is None:
        parser.error("Specify a benchmark dump and --output")

    report = analyze(args.dump, profile=args.profile)
    args.output.write_text(json.dumps(report, indent=2, allow_nan=False) + "\n", encoding="utf-8")


if __name__ == "__main__":
    raise SystemExit(main())

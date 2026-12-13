import argparse
import json
import math
import textwrap
from collections import defaultdict
from pathlib import Path
from statistics import fmean, median

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.lines import Line2D
from matplotlib.patches import Patch
from matplotlib.ticker import FuncFormatter, MaxNLocator


BASELINE = "CCMath public API"
GENERIC = "CCMath generic"
BUILTIN = "CCMath compiler builtin"
CONTROL = "No-math control"
RUNTIME_CONTROLS = {CONTROL, "Multiplication chain"}
DIFFICULTIES = ("Common inputs", "Hard inputs")
RUNTIME_COMPILE = "Runtime compile"
MEASUREMENTS = ("Runtime", "Runtime compile time", "Compile-time initialization")
PRECISIONS = {"f32": "float", "f64": "double", "ld": "long double"}
COLORS = {
    BASELINE: "#087e72",
    GENERIC: "#0072b2",
    "std": "#7657a1",
    CONTROL: "#6d7178",
    "AMD LibM": "#cb671c",
    "Arm Optimized Routines": "#43758a",
    "Intel DPC++ Compiler LibM": "#7657a1",
    "OpenLibm": "#a27f0e",
    "musl": "#b53e5c",
    "LLVM libc": "#3b4b6b",
    "GNU libm": "#52763e",
    "CORE-MATH": "#9a4437",
    "Boost.Math": "#714872",
    "GCEM": "#128375",
    "GNU libmvec (SSE2)": "#648491",
    "GNU libmvec (AVX2)": "#22495b",
    "GNU libmvec (AVX-512)": "#48677c",
    "Multiplication chain": "#6d7178",
    "MPFR": "#96325b",
    "All cases": "#344454",
}
ALIASES = {name.casefold(): name for name in COLORS} | {
    "ccmath": BASELINE,
    "ccmath public": BASELINE,
    "ccmath_public": BASELINE,
    "ccmath_builtin": BUILTIN,
    "builtin": BUILTIN,
    "ccmath_generic": GENERIC,
    "amd_libm": "AMD LibM",
    "arm_libm": "Arm Optimized Routines",
    "intel_libm": "Intel DPC++ Compiler LibM",
    "intel dpc++ libm": "Intel DPC++ Compiler LibM",
    "llvm_libc": "LLVM libc",
    "glibc": "GNU libm",
    "glibc_libm": "GNU libm",
    "gnu libm (glibc)": "GNU libm",
    "core_math": "CORE-MATH",
    "boost_math": "Boost.Math",
    "gcem_integer": "GCEM integer",
    "libmvec_sse2": "GNU libmvec (SSE2)",
    "libmvec_avx2": "GNU libmvec (AVX2)",
    "libmvec_avx512": "GNU libmvec (AVX-512)",
    "multiply": "Multiplication chain",
    "add_control": CONTROL,
}
CCMATH = {BASELINE, GENERIC}
COMPACT_LABELS = {
    BASELINE: "CCMath\npublic API",
    GENERIC: "CCMath\ngeneric",
    CONTROL: "No-math\ncontrol",
    "AMD LibM": "AMD\nLibM",
    "Arm Optimized Routines": "Arm\nOptimized\nRoutines",
    "Intel DPC++ Compiler LibM": "Intel\nDPC++\nCompiler\nLibM",
    "OpenLibm": "OpenLibm",
    "LLVM libc": "LLVM\nlibc",
    "GNU libm": "GNU\nlibm",
    "CORE-MATH": "CORE-\nMATH",
    "Boost.Math": "Boost.Math",
    "All cases": "All\ncases",
}
INK = "#182a34"
MUTED = "#465d68"
GRID = "#dbe3e8"


def plot_label(value):
    labels = {"\u00d7": "x", "\u00b7": "|", "\u2013": "-", "\u2014": "-", "\u2019": "'", "\u00b5": "u"}
    text = value.translate(str.maketrans(labels))
    return "\u2192".join(section.encode("ascii", "backslashreplace").decode("ascii")
                          for section in text.split("\u2192"))


def library_name(value):
    return ALIASES.get(value.casefold(), plot_label(value))


def library_order(name):
    order = tuple(COLORS)
    name = "std" if name.startswith("std::") else name
    return (order.index(name) if name in COLORS else len(order), name.casefold())


def color(name):
    return COLORS.get("std" if name.startswith("std::") else name, "#536779")


def positive(value):
    return isinstance(value, (int, float)) and not isinstance(value, bool) and math.isfinite(value) and value > 0


def number(value):
    if abs(value) < .1 and value != 0:
        return format(value, ".3g")

    return format(value, ",.2f").rstrip("0").rstrip(".")


def constant_cases(source):
    if source is None:
        return {}

    if source.get("measurement") != "Compile-time initialization":
        raise ValueError("Expected constant-initialization results")

    return {
        (group["precision"], group["workload"]): {
            library_name(variant["library"]) for variant in group["variants"]
            if variant["library"] != CONTROL and positive(variant.get("latency"))
        }
        for entry in source["functions"] for group in entry["groups"]
    }


def report_groups(source):
    difficulties = (RUNTIME_COMPILE,) if source["measurement"] == "Runtime compile time" else DIFFICULTIES
    constants = source.get("constantCases", {})
    for entry in source["functions"]:
        name = plot_label(entry["name"])
        for group in entry["groups"]:
            difficulty = group.get("difficulty", difficulties[0])
            if difficulty not in difficulties:
                raise ValueError(f"Unknown workload difficulty: {difficulty}")

            variants = []
            for variant in group["variants"]:
                library = library_name(variant["library"])
                if library != BUILTIN and positive(variant.get("latency")):
                    variants.append(dict(variant, library=library))

            reference = library_name(group.get("referenceLibrary", BASELINE))
            if reference == BUILTIN:
                if not any(variant["library"] == GENERIC for variant in variants):
                    continue

                reference = GENERIC
                for variant in variants:
                    if "matchedBaseline" in variant:
                        variant["separateBatch"] = True
                        variant.pop("matchedBaseline")

            measured = constants.get((group["precision"], group["workload"]), set())
            constant = measured & {variant["library"] for variant in variants}
            yield name, dict(group, variants=variants, difficulty=difficulty, constant=constant, referenceLibrary=reference)


def baseline_for(variants, library=BASELINE):
    times = [variant["latency"] for variant in variants if variant["library"] == library]
    return median(times) if times else None


def matched_baseline(variant, baseline):
    if variant.get("separateBatch"):
        return None

    paired = variant.get("matchedBaseline")
    return paired if positive(paired) else baseline


def summary_inputs(groups, difficulties):
    raw = {name: defaultdict(list) for name in difficulties}
    matched = {name: defaultdict(list) for name in difficulties}
    layout = {name: defaultdict(list) for name in difficulties}
    pooled = []
    for _, group in groups:
        difficulty = group["difficulty"]
        variants = group["variants"]
        baseline_library = group.get("referenceLibrary", BASELINE)
        baseline = baseline_for(variants, baseline_library)
        for variant in variants:
            library = variant["library"]
            elapsed = variant["latency"]
            raw[difficulty][library].append(elapsed)
            if library in RUNTIME_CONTROLS:
                continue

            pooled.append(elapsed)
            reference = matched_baseline(variant, baseline)
            if reference is not None and library != baseline_library:
                matched[difficulty][library].append(elapsed / reference)

            scale_reference = reference if reference is not None else baseline
            if scale_reference is not None and library != baseline_library:
                layout[difficulty][library].append(elapsed / scale_reference)

    return raw, matched, layout, pooled


def timing_title(measurement, unit):
    if measurement == "Runtime":
        return f"Batch time ({unit})"

    return f"Compiler wall time ({unit})"


def compiler_label(source):
    if not source.get("compiler"):
        return ""

    if source["measurement"] == "Runtime":
        role = "Benchmark harness compiler"
    else:
        role = "Compiler under test"

    return f"{role}: {plot_label(source['compiler'])}"


def run_details(source):
    testbed = plot_label(source.get("testbed", ""))
    collected = plot_label(source.get("collected", ""))
    revision = plot_label(source.get("commit", ""))[:12]
    metadata = " | ".join(part for part in (testbed, collected, revision) if part)
    cpus = [plot_label(cpu) for cpu in source.get("cpus", ()) if cpu]
    cpu_label = "Guest CPU: " if testbed == "Bencher Intel v1" else "CPU: "
    details = cpu_label + " | ".join(dict.fromkeys(cpus)) if cpus else ""
    return compiler_label(source), details, metadata


def footer(fig, source, message):
    lines = [line for text in (message, *run_details(source)) for line in textwrap.wrap(text, width=135)]
    vertical = min(1, 10 / fig.get_figheight())
    if lines:
        fig.text(.035, .033 * vertical, "\n".join(lines), color=MUTED, fontsize=9.6, va="bottom", linespacing=1.35)


def format_axis(axis, values, ylabel, ratio=False):
    axis.yaxis.set_major_locator(MaxNLocator(nbins=5, min_n_ticks=3))
    axis.set_ylim(0, max(values, default=1) * 1.27)
    axis.set_ylabel(ylabel, fontsize=9.5, color=MUTED, labelpad=9)
    axis.yaxis.set_major_formatter(FuncFormatter(lambda value, _position: number(value)))
    axis.tick_params(axis="y", length=0, labelsize=8.5, pad=5, colors=MUTED)
    axis.tick_params(axis="x", length=0, labelsize=8.5, pad=6, colors=MUTED)
    axis.set_axisbelow(True)
    axis.grid(axis="y", color=GRID, linewidth=.65)
    for side, spine in axis.spines.items():
        spine.set_visible(side == "bottom")

    axis.spines["bottom"].set_color("#a8bac8")
    if ratio and axis.get_ylim()[1] >= 1:
        axis.axhline(1, color=MUTED, linewidth=.6, linestyle="--")


def bars(axis, observations, ylabel, constant, ratio=False):
    labels = []
    heights = []
    for position, (name, value, count) in enumerate(observations):
        label = COMPACT_LABELS.get(name) or textwrap.fill(name, width=10, break_long_words=False)
        if name in constant or name in {GENERIC, "GCEM", "GCEM integer"}:
            label += "\n(constant)"

        labels.append(label)
        axis.bar(position, value, width=.58, color=color(name), linewidth=0)
        heights.append(value)
        annotation = number(value)
        if value >= 1_000_000:
            annotation = f"{value / 1_000_000:.3g}M"
        elif value >= 1_000:
            annotation = f"{value / 1_000:.3g}k"

        if ratio:
            annotation += "x"

        axis.annotate(f"{annotation}\nn={count:,}", (position, value), xytext=(0, 4), textcoords="offset points",
                      color=INK, fontsize=8.0, linespacing=1.15, va="bottom", ha="center")

    center = (len(labels) - 1) / 2
    axis_width = axis.get_position().width * axis.get_figure().get_figwidth()
    half_width = max(1.1 if axis_width < 2 else 1.6, len(labels) / 2 + .15)
    axis.set_xticks(range(len(labels)), labels)
    for tick, (name, *_) in zip(axis.get_xticklabels(), observations, strict=True):
        if name in CCMATH:
            tick.set_fontweight("bold")

    axis.set_xlim(center - half_width, center + half_width)
    format_axis(axis, heights, ylabel, ratio)
    width_per_bar = axis_width / (2 * half_width)
    axis.tick_params(axis="x", labelsize=min(8.4, max(6.8, width_per_bar * 15)))


def statistic_label(source):
    statistic = source.get("statistic")
    repetitions = source.get("repetitions")
    if statistic is None:
        return ""

    if repetitions is None:
        return statistic.capitalize()

    noun = "repetition" if repetitions == 1 else "repetitions"
    return f"{statistic.capitalize()} of {repetitions} {noun}"


def timing_panels(groups):
    primary = defaultdict(list)
    isolated = defaultdict(list)
    for group in groups:
        precision = PRECISIONS.get(group["precision"], group["precision"])
        label = plot_label(group.get("label") or f"{precision} | {group['workload']}")
        signature, _, output = label.removeprefix("ccm::").partition(" \u2192 ")
        difficulty = group["difficulty"]
        reference = group["referenceLibrary"]
        variants = {}
        for variant in sorted(group["variants"], key=lambda item: library_order(item["library"])):
            library = variant["library"]
            if positive(variant.get("matchedBaseline")) and not variant.get("separateBatch"):
                matched = {"library": reference, "latency": variant["matchedBaseline"],
                           "latencyStdDev": variant.get("matchedBaselineStdDev")}
                heading = f"{difficulty.removesuffix(' inputs')}\n{signature}"
                isolated[library].append((heading, reference, {reference: matched, library: variant}))
            else:
                variants[library] = variant

        if variants:
            primary[difficulty].append((f"{output} {signature}".strip(), reference, variants))

    for difficulty in (*DIFFICULTIES, RUNTIME_COMPILE):
        if difficulty in primary:
            yield difficulty, primary[difficulty]

    for library, cases in isolated.items():
        yield f"{library} batch", cases


def time_change(baseline, peer):
    if baseline is None or peer is None or peer.get("separateBatch"):
        return "-", MUTED

    change = (baseline["latency"] / peer["latency"] - 1) * 100
    if abs(change) < .05:
        return "Same to 0.1%", MUTED

    interval = peer.get("changeInterval")
    neutral = interval is not None and interval[0] <= 0 <= interval[1]
    if change < 0:
        return f"{-change:.1f}% less time", MUTED if neutral else "#006C58"

    return f"{change:,.1f}% more time", MUTED if neutral else "#984524"


def comparison_rows(cases, unit, paired):
    libraries = sorted({name for _, _, variants in cases for name in variants}, key=library_order)
    if paired:
        for library in libraries:
            if library in CCMATH:
                continue

            label = "Arm" if library == "Arm Optimized Routines" else library
            yield f"CCMath vs {label}", [time_change(variants.get(ref), variants.get(library))
                                        for _, ref, variants in cases]

    if CONTROL in libraries:
        for library in libraries:
            if library in CCMATH or library in {"GCEM", "GCEM integer"}:
                label = "CCMath" if library in CCMATH else library
                differences = []
                for _, _, variants in cases:
                    if library in variants and CONTROL in variants:
                        difference = variants[library]["latency"] - variants[CONTROL]["latency"]
                        differences.append((f"{difference:+.2f} {unit}", MUTED))
                    else:
                        differences.append(("-", MUTED))

                yield f"{label} vs control", differences


def group_width(variants):
    return max(4, len(variants) + 1.5)


def grouped_bars(axis, cases, divisor, ylabel):
    centers = []
    heights = []
    edge = 0
    for _, _, variants in cases:
        span = group_width(variants)
        center = edge + span / 2
        centers.append(center)
        edge += span
        for index, (library, variant) in enumerate(variants.items()):
            x = center + index - (len(variants) - 1) / 2
            value = variant["latency"] / divisor
            deviation = variant.get("latencyStdDev")
            spread = deviation / divisor if positive(deviation) else 0
            low, high = variant.get("interval", (max(0, value - spread), value + spread))
            axis.bar(x, value, width=.88, color=color(library), linewidth=0)
            if high > low:
                axis.errorbar(x, value, yerr=[[value - low], [high - value]], fmt="none",
                              ecolor=INK, elinewidth=.95, capsize=2, capthick=.9)

            heights.append(high)
            label = f"{value:.2f}" if .1 <= value < 1000 else number(value)
            axis.annotate(label, (x, high), xytext=(0, 5), textcoords="offset points",
                          ha="center", va="bottom", color=INK, fontsize=10, weight="bold")

    axis.set_xlim(0, edge)
    axis.set_xticks(centers, [label for label, _, _ in cases], weight="bold")
    format_axis(axis, heights, ylabel)
    axis.tick_params(axis="x", labelsize=11, colors=INK)
    axis.tick_params(axis="y", labelsize=9.5)
    axis.grid(axis="x", color=GRID, linewidth=.65)
    axis.spines["bottom"].set_visible(False)
    return [center / edge for center in centers]


def function_figure(source, function, groups):
    title = f"Generic {function}" if all(group["referenceLibrary"] == GENERIC for group in groups) else function
    return grouped_figure(source, title, list(timing_panels(groups)))


def grouped_figure(source, title, sections, recipes=()):
    measurement = source["measurement"]
    unit = source["unit"]
    divisor = source.get("batchSize", 1)
    ylabel = f"{unit} / call" if "batchSize" in source else source.get("timingLabel") or timing_title(measurement, unit)
    variants = [variant for _, cases in sections for _, _, implementations in cases for variant in implementations.values()]
    libraries = sorted({variant["library"] for variant in variants}, key=library_order)
    paired = any("changeInterval" in variant for variant in variants)
    panels = [(heading, cases, list(comparison_rows(cases, unit, paired))) for heading, cases in sections]
    widest = max(sum(group_width(variants) for _, _, variants in cases) for _, cases, _ in panels)
    width = max(15.8, .67 * widest)
    legend_rows = math.ceil(len(libraries) / 9)
    header = 1.38 + .32 * legend_rows + .23 * len(recipes)
    height = header + sum(3.88 + .28 * len(rows) for _, _, rows in panels) + 1.24
    figure = plt.figure(figsize=(width, height), facecolor="white")
    figure.text(.035, 1 - .57 / height, title, color=INK, fontsize=23, weight="bold")
    figure.text(.97, 1 - .56 / height, source.get("target", measurement), ha="right", color=MUTED, fontsize=16, weight="bold")

    notes = [statistic_label(source), "Lower is better"]
    if any("interval" in variant for variant in variants):
        notes.append("Whiskers show 95% paired bootstrap intervals")
    elif any(positive(variant.get("latencyStdDev")) for variant in variants):
        notes.append("Whiskers show one sample standard deviation")

    notes.append("Each chart starts at zero")
    figure.text(.035, 1 - .97 / height, "  /  ".join(filter(None, notes)), fontsize=11.3, color=MUTED)
    figure.legend(handles=[Patch(facecolor=color(name), label=name) for name in libraries],
                  loc="upper left", bbox_to_anchor=(.035, 1 - 1.17 / height), borderaxespad=0, borderpad=0,
                  ncols=math.ceil(len(libraries) / legend_rows), frameon=False, fontsize=11,
                  labelcolor=INK, handlelength=1.25, columnspacing=1.35)

    for index, recipe in enumerate(recipes):
        figure.text(.035, 1 - (header - .23 * (len(recipes) - index)) / height, recipe, fontsize=10.8, color=MUTED)

    left = .155 if any(rows for _, _, rows in panels) else .09
    span = .97 - left
    top = header
    for heading, cases, rows in panels:
        figure.text(.035, 1 - (top + .27) / height, heading, color=INK, fontsize=14, weight="bold")
        bottom = top + 3.04
        axis = figure.add_axes([left, 1 - bottom / height, span, 2.55 / height])
        centers = grouped_bars(axis, cases, divisor, ylabel)
        offset = .82 if "\n" in cases[0][0] else .59
        for index, (label, changes) in enumerate(rows):
            y = 1 - (bottom + offset + index * .28) / height
            figure.text(.035, y, label, color=MUTED, fontsize=10.4, weight="bold")
            for position, (text, shade) in zip(centers, changes, strict=True):
                figure.text(left + span * position, y, text, color=shade, ha="center", fontsize=10.7, weight="bold")

        top += 3.88 + .28 * len(rows)

    note = ""
    if paired:
        note = "Percentages compare paired medians relative to each peer. Gray means the 95% interval includes zero."
    elif CONTROL in libraries:
        note = "The no-math control measures compiler overhead. Differences show the extra time for initialization."

    footer(figure, source, note)
    return figure


def summary_panel(figure, bounds, samples, pooled, ylabel, constant, outliers, average, ratio=False):
    observations = [(library, average(samples[library]), len(samples[library]))
                    for library in sorted(samples, key=library_order) if not (ratio and library == BASELINE)]
    if pooled:
        observations.append(("All cases", average(pooled), len(pooled)))

    if not observations:
        axis = figure.add_axes(bounds)
        axis.set_axis_off()
        return

    main, separate = [], []
    for observation in observations:
        panel = separate if observation[0] in outliers else main
        panel.append(observation)

    if not main or not separate:
        bars(figure.add_axes(bounds), observations, ylabel, constant, ratio)
        return

    left, bottom, width, height = bounds
    separate_fraction = min(.48, max(.22, len(separate) / len(observations)))
    main_width = width * (1 - separate_fraction) - .043
    separate_width = width * separate_fraction
    bars(figure.add_axes([left, bottom, main_width, height]), main, ylabel, constant, ratio)
    separate_axis = figure.add_axes([left + width - separate_width, bottom, separate_width, height])
    separate_axis.set_title("Separate scale", fontsize=8.5, loc="left", color=INK)
    bars(separate_axis, separate, "", constant, ratio)


def summary_footer(figure, source, groups, statistic, average, pooled, controls):
    measurement = source["measurement"]
    repetitions = source.get("repetitions")
    if measurement == "Runtime":
        inputs = source.get("inputLabel", f"{source.get('batchSize', 4096):,} seeded inputs")
        method = [f"{inputs} per batch."]
        if repetitions:
            method.append(f"Warmup and {repetitions} interleaved repetitions.")
    else:
        inputs = "input types" if measurement == "Runtime compile time" else "literals"
        method = [f"Same compiler flags and {inputs}."]
        if repetitions:
            method.append(f"Warmup and {repetitions} alternating compiles.")

    if source.get("explicitPaths") and any(group["referenceLibrary"] == GENERIC for _, group in groups):
        method.append("Ratios use CCMath generic, our worst-case software baseline.")

    if measurement == "Runtime" and any(group["constant"] or
                                        any(variant["library"] == GENERIC for variant in group["variants"])
                                        for _, group in groups):
        method.append("(constant) marks a constexpr-capable path.")

    method = [line for item in method for line in textwrap.wrap(item, width=66)]
    details = [line.rstrip(" |") for item in run_details(source) for line in textwrap.wrap(item, width=70)]
    top = .14 + .018 * max(0, len(method) - 4, len(details) - 4)
    figure.add_artist(Line2D([.06, .965], [top, top], color=GRID, linewidth=1, transform=figure.transFigure))

    if pooled:
        figure.text(.06, top - .018, f"{statistic} across all cases", color=INK, fontsize=11, weight="bold", va="top")
        figure.text(.06, top - .043, f"{number(average(pooled))} {source['unit']}", color=COLORS["All cases"],
                    fontsize=19, weight="bold", va="top")

        weighting = "Equal-weight mean of case means" if statistic == "Mean" else "Median of case medians"
        sample = f"n={len(pooled):,}" + (" | Controls excluded" if controls else "")
        figure.text(.06, top - .082, f"{sample}\n{weighting}", color=MUTED, fontsize=9.4, va="top", linespacing=1.35)

    for left, title, lines in ((.30, "Method", method), (.63, "Run details", details)):
        if lines:
            figure.text(left, top - .018, title, color=INK, fontsize=11, weight="bold", va="top")
            figure.text(left, top - .046, "\n".join(lines), color=MUTED, fontsize=9.4, va="top", linespacing=1.35)

    return top


def summary_figure(source, groups):
    measurement = source["measurement"]
    statistic_name = "Mean" if source.get("statistic") == "mean" else "Median"
    average = fmean if statistic_name == "Mean" else median
    runtime_compile = measurement == "Runtime compile time"
    difficulties = (RUNTIME_COMPILE,) if runtime_compile else DIFFICULTIES
    raw, matched, layout, pooled = summary_inputs(groups, difficulties)
    figure = plt.figure(figsize=(16, 10), facecolor="white")
    figure.text(.06, .95, f"Benchmark {statistic_name.lower()}s", color=INK, fontsize=25, fontweight="bold", va="top")
    unit = source["unit"]
    statistic = statistic_label(source)
    subtitle = " | ".join(part for part in (measurement, statistic, source.get("coverage"),
                                             "Lower is better for both time and ratio") if part)
    figure.text(.06, .899, subtitle, color=MUTED, fontsize=11, va="top")

    controls = any(RUNTIME_CONTROLS.intersection(samples) for samples in raw.values())
    footer_top = summary_footer(figure, source, groups, statistic_name, average, pooled, controls)
    bottom = footer_top + .082
    height = (.793 - bottom - .127) / 2

    cutoff = source["cutoff"]
    for column, difficulty in enumerate(difficulties):
        left = .070 + column * .480
        figure.text(left, .844, difficulty, color=INK, fontsize=15, fontweight="bold", va="top")
        constant = {library for _, group in groups if group["difficulty"] == difficulty for library in group["constant"]}
        difficulty_pool = [value for library, values in raw[difficulty].items() if library not in RUNTIME_CONTROLS
                           for value in values]
        peer_ratios = matched[difficulty]
        has_comparison = any(library != BASELINE for library in peer_ratios)
        raw_outliers = {library for library, ratios in layout[difficulty].items() if average(ratios) >= cutoff}
        ratio_outliers = {library for library, ratios in peer_ratios.items() if average(ratios) >= cutoff}
        width = .84 if runtime_compile else .415
        raw_bottom = .793 - height if has_comparison else bottom
        raw_bounds = [left, raw_bottom, width, .793 - raw_bottom]
        ylabel = source.get("timingLabel") or timing_title(measurement, unit)
        summary_panel(figure, raw_bounds, raw[difficulty], difficulty_pool, ylabel, constant, raw_outliers, average)

        if has_comparison:
            summary_panel(figure, [left, bottom, width, height], peer_ratios, (), "vs matched CCMath (x)",
                          constant, ratio_outliers, average, ratio=True)

    return figure


def render(source, output, cutoff, constants=None, detail_workloads=None):
    measurement = source.get("measurement", "Runtime")
    if measurement not in MEASUREMENTS:
        raise ValueError(f"Unknown measurement: {measurement}")

    unit = source.get("unit", "ns" if measurement == "Runtime" else "ms")
    if unit not in ("ns", "ms"):
        raise ValueError(f"Unknown unit: {unit}")

    statistic = source.get("statistic")
    if statistic is not None and statistic not in ("median", "mean"):
        raise ValueError(f"Unknown case statistic: {statistic}")

    repetitions = source.get("repetitions")
    if repetitions is not None and (type(repetitions) is not int or repetitions < 1):
        raise ValueError("Repetitions must be a positive integer")

    if constants is not None and measurement != "Runtime":
        raise ValueError("Constant labels apply to runtime charts")

    source = dict(source, measurement=measurement, unit=unit, cutoff=cutoff, constantCases=constant_cases(constants))
    groups = list(report_groups(source))
    plt.rcParams.update({"font.family": "DejaVu Sans", "axes.unicode_minus": False})
    prefix = measurement.lower().replace(" ", "-")
    section = "constant-initialization" if measurement == "Compile-time initialization" else prefix
    directory = output / section
    directory.mkdir()
    summary = output / f"{section}-{statistic or 'median'}s.png"
    figure = summary_figure(source, groups)
    figure.savefig(summary, dpi=180)
    plt.close(figure)

    overview = [f"## {measurement}", f"![{measurement} {statistic or 'median'}s]({summary.name})"]
    functions = {}
    profiles = defaultdict(set)
    batches = defaultdict(dict)
    for name, group in groups:
        if detail_workloads is not None and group["workload"] not in detail_workloads:
            continue

        if not any(variant["library"] not in CCMATH for variant in group["variants"]):
            continue

        function = name.removeprefix("ccm::")
        functions.setdefault(function, []).append(group)
        profiles[function].add(group["difficulty"].removesuffix(" inputs"))
        for variant in group["variants"]:
            if variant.get("reportUrl"):
                batches[function][variant["reportUrl"]] = None

    index = {}
    details = []
    for function, cases in functions.items():
        filename = "".join(char if char.isalnum() or char in "-_" else "-" for char in function) + ".png"
        with (directory / filename).open("xb") as stream:
            figure = function_figure(source, function, cases)
            figure.savefig(stream, format="png", dpi=150)
            plt.close(figure)

        label = " and ".join(sorted(profiles[function])).capitalize()
        index[function] = f"[{label}](#{prefix}-for-{function})"
        caption = f"{measurement} for {function}, {label.lower()} inputs by overload"
        details.extend([f"### {measurement} for {function}", f"![{caption}]({section}/{filename})"])
        if batches[function]:
            links = [f"[{index}]({url})" for index, url in enumerate(batches[function], 1)]
            details.append("Bencher batches " + ", ".join(links))

        details.append("[Back to top](#ccmath-benchmarks)")

    return overview, details, index


def main():
    parser = argparse.ArgumentParser(description="Render workload and summary charts from Bencher results")
    parser.add_argument("input", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--cutoff", type=float, default=10)
    parser.add_argument("--constant-results", type=Path)
    parser.add_argument("--preview-workload", action="append")
    args = parser.parse_args()
    if not math.isfinite(args.cutoff) or args.cutoff <= 1:
        parser.error("--cutoff must be greater than one")

    with args.input.open(encoding="utf-8") as stream:
        source = json.load(stream)

    constants = json.loads(args.constant_results.read_text(encoding="utf-8")) if args.constant_results else None
    args.output.mkdir()
    overview, details, index = render(source, args.output, args.cutoff, constants, args.preview_workload)
    lines = ["# CCMath benchmarks"]
    if index:
        lines.extend(["## Index", "\n".join(f"- {name} {index[name]}" for name in sorted(index))])

    lines.extend([*overview, *details])
    (args.output / "README.md").write_text("\n\n".join(lines) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()

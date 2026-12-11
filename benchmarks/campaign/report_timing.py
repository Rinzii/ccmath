import argparse
import json
import math
import textwrap
from collections import defaultdict
from pathlib import Path
from statistics import fmean, median
from tempfile import TemporaryDirectory

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.backends.backend_pdf import PdfPages
from matplotlib.ticker import FuncFormatter, LogLocator, MaxNLocator
from pypdf import PdfReader, PdfWriter


BASELINE = "CCMath public API"
CONTROL = "No-math control"
RUNTIME_CONTROLS = {CONTROL, "Multiplication chain"}
DIFFICULTIES = ("Common inputs", "Hard inputs")
RUNTIME_COMPILE = "Runtime compile"
MEASUREMENTS = ("Runtime", "Runtime compile time", "Compile-time initialization")
PRECISIONS = {"f32": "float", "f64": "double", "ld": "long double"}
COLORS = {
    BASELINE: "#087e72",
    "CCMath generic": "#6153a6",
    "CCMath compiler builtin": "#b25717",
    CONTROL: "#6d7178",
    "AMD LibM": "#89491b",
    "Intel DPC++ Compiler LibM": "#245b96",
    "OpenLibm": "#637722",
    "musl": "#b53e5c",
    "LLVM libc": "#475e97",
    "GNU libm": "#52763e",
    "CORE-MATH": "#9a4437",
    "Boost.Math": "#714872",
    "GCEM": "#227b96",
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
    "ccmath_builtin": "CCMath compiler builtin",
    "ccmath_generic": "CCMath generic",
    "amd_libm": "AMD LibM",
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
CCMATH = {BASELINE, "CCMath generic", "CCMath compiler builtin"}
CCMATH_MEDIAN_LABELS = {
    BASELINE: "CCMath\npublic API",
    "CCMath generic": "CCMath\ngeneric",
    "CCMath compiler builtin": "CCMath\ncompiler\nbuiltin",
}
COMPACT_LABELS = {
    BASELINE: "CCMath\npublic API",
    "CCMath generic": "CCMath\ngeneric",
    "CCMath compiler builtin": "CCMath\ncompiler builtin",
    CONTROL: "No-math\ncontrol",
    "AMD LibM": "AMD\nLibM",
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
    return (order.index(name) if name in COLORS else len(order), name.casefold())


def color(name):
    return COLORS.get(name, "#536779")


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

            variants = [dict(variant, library=library_name(variant["library"]))
                        for variant in group["variants"] if positive(variant.get("latency"))]
            measured = constants.get((group["precision"], group["workload"]), set())
            constant = measured & {variant["library"] for variant in variants}
            yield name, dict(group, variants=variants, difficulty=difficulty, constant=constant)


def baseline_for(variants, library=BASELINE):
    times = [variant["latency"] for variant in variants if variant["library"] == library]
    return median(times) if times else None


def matched_baseline(variant, baseline):
    if variant.get("separateBatch"):
        return None

    paired = variant.get("matchedBaseline")
    return paired if positive(paired) else baseline


def workload_panels(variants, cutoff, reference=BASELINE):
    baseline = baseline_for(variants, reference)
    main, separate = [], []
    for variant in variants:
        matched = matched_baseline(variant, baseline)
        ratio = variant["latency"] / matched if matched is not None else None
        scale_ratio = ratio
        if variant.get("separateBatch") and baseline is not None:
            scale_ratio = variant["latency"] / baseline

        if variant["library"] not in (reference, CONTROL) and scale_ratio is not None and scale_ratio >= cutoff:
            separate.append((variant, ratio))
        else:
            main.append(variant)

    return main, separate


def workload_log_pair(variants, cutoff, reference=BASELINE):
    if len(variants) != 2:
        return None

    baseline = next((variant for variant in variants if variant["library"] == reference), None)
    gcem = next((variant for variant in variants if variant["library"] in {"GCEM", "GCEM integer"}), None)
    if baseline is None or gcem is None:
        return None

    paired = positive(gcem.get("matchedBaseline"))
    if paired:
        baseline = dict(baseline, latency=gcem["matchedBaseline"], latencyStdDev=gcem.get("matchedBaselineStdDev"),
                        reportUrl=gcem.get("matchedBaselineReportUrl"))

    ratio = gcem["latency"] / baseline["latency"]
    if max(ratio, 1 / ratio) < cutoff:
        return None

    slowdowns = {} if gcem.get("separateBatch") else {gcem["library"]: (ratio, paired)}
    return [baseline, gcem], slowdowns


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


def compiler_label(source, compact=False):
    if not source.get("compiler"):
        return ""

    if source["measurement"] == "Runtime":
        role = "Harness" if compact else "Benchmark harness compiler"
    else:
        role = "Compiler under test"

    return f"{role}: {plot_label(source['compiler'])}"


def footer(fig, source, message):
    testbed = plot_label(source.get("testbed", ""))
    collected = plot_label(source.get("collected", ""))
    revision = plot_label(source.get("commit", ""))[:12]
    metadata = " | ".join(part for part in (testbed, collected, revision) if part)
    cpus = [plot_label(cpu) for cpu in source.get("cpus", ()) if cpu]
    details = "Guest CPU: " + " | ".join(dict.fromkeys(cpus)) if cpus else ""
    lines = [line for text in (message, compiler_label(source), details, metadata)
             for line in textwrap.wrap(text, width=135)]
    vertical = min(1, 10 / fig.get_figheight())
    if lines:
        fig.text(.075, .033 * vertical, "\n".join(lines), color=MUTED, fontsize=7.8, va="bottom", linespacing=1.35)

    runs = source.get("runs")
    if not runs:
        runs = [{"label": "GitHub Actions run", "url": source["runUrl"]}] if source.get("runUrl") else []

    for offset, run in enumerate(reversed(runs)):
        fig.text(.971, (.033 + offset * .016) * vertical, plot_label(run["label"]), color=color(BASELINE), fontsize=8,
                 va="bottom", ha="right", url=run["url"])


def format_axis(axis, values, ylabel, ratio=False, lower=0):
    if lower:
        axis.set_yscale("log")
        axis.yaxis.set_major_locator(LogLocator(base=10, subs=(1, 2, 5)))
    else:
        axis.yaxis.set_major_locator(MaxNLocator(nbins=5, min_n_ticks=3))

    axis.set_ylim(lower, max(values, default=1) * 1.27)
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


def bars(axis, observations, ylabel, label_width, constant, ratio=False, slowdowns=None, log_scale=False):
    labels = []
    heights = []
    largest = max(value for _, value, _, _, _ in observations)
    lower = 0
    if log_scale:
        smallest = min(value for _, value, _, _, _ in observations)
        lower = 10 ** math.floor(math.log10(smallest))
        if smallest <= 1.2 * lower:
            lower /= 10

    compact = len(observations) >= 8 or label_width == 10
    clipped = False
    for position, (name, value, count, url, deviation) in enumerate(observations):
        label = COMPACT_LABELS.get(name) if compact else None
        if label is None and name in CCMATH and len(observations) >= 6:
            label = COMPACT_LABELS[name]

        if count is not None and name in CCMATH_MEDIAN_LABELS:
            label = CCMATH_MEDIAN_LABELS[name]

        if name == "CCMath generic":
            label = "CCMath\ngeneric\n(constant)" if compact or count is not None else "CCMath\ngeneric (constant)"
        elif name in {"GCEM", "GCEM integer"}:
            label = f"{name}\n(constant)"
        elif label is None:
            display_name = f"{name} (constant)" if name in constant else name
            label = textwrap.fill(display_name, width=label_width, break_long_words=False)
        elif name in constant:
            label += "\n(constant)"

        labels.append(label)
        axis.bar(position, value - lower, width=.58, bottom=lower, color=color(name), linewidth=0)
        annotation_height = value
        if positive(deviation):
            low = min(value - lower, deviation)
            high = min(2 * largest - value, deviation)
            annotation_height += high
            axis.errorbar(position, value, yerr=[[low], [high]], fmt="none",
                          ecolor=INK, elinewidth=.8, capsize=3, capthick=.8, zorder=3)
            if high < deviation:
                axis.plot(position, annotation_height, marker="^", markersize=3, color=INK, zorder=4)

            clipped |= low < deviation or high < deviation

        heights.append(annotation_height)
        annotation = number(value)
        if count is not None and value >= 1_000_000:
            annotation = f"{value / 1_000_000:.3g}M"
        elif count is not None and value >= 1_000:
            annotation = f"{value / 1_000:.3g}k"

        if ratio:
            annotation += "x"

        if slowdowns is not None and name in slowdowns:
            slowdown, paired = slowdowns[name]
            annotation += f"\n{number(slowdown)}x" + ("*" if paired else "")

        if count is not None:
            annotation += f"\nn={count:,}"

        axis.annotate(annotation, (position, annotation_height), xytext=(0, 4), textcoords="offset points",
                      color=INK, fontsize=8.0, linespacing=1.15, va="bottom", ha="center", url=url)

    center = (len(labels) - 1) / 2
    axis_width = axis.get_position().width * axis.get_figure().get_figwidth()
    narrow_summary = observations[0][2] is not None and axis_width < 2
    half_width = max(1.1 if narrow_summary else 1.6, len(labels) / 2 + .15)
    axis.set_xticks(range(len(labels)), labels)
    for tick, (name, *_) in zip(axis.get_xticklabels(), observations, strict=True):
        if name in CCMATH:
            tick.set_fontweight("bold")

    axis.set_xlim(center - half_width, center + half_width)
    format_axis(axis, heights, ylabel, ratio, lower)
    if compact:
        width_per_bar = axis_width / (2 * half_width)
        size = min(8.4, max(6.8, width_per_bar * 15))
        axis.tick_params(axis="x", labelsize=size)

    return clipped


def statistic_label(source):
    statistic = source.get("statistic")
    repetitions = source.get("repetitions")
    if statistic is None:
        return ""

    if repetitions is None:
        return statistic.capitalize()

    noun = "repetition" if repetitions == 1 else "repetitions"
    return f"{statistic.capitalize()} of {repetitions} {noun}"


def timing_observation(variant):
    return variant["library"], variant["latency"], None, variant.get("reportUrl"), variant.get("latencyStdDev")


def control_deltas(variants, unit):
    controls = [variant["latency"] for variant in variants if variant["library"] == CONTROL]
    if not controls:
        return ""

    control = median(controls)
    deltas = []
    for variant in variants:
        if variant["library"] in (BASELINE, "GCEM"):
            difference = variant["latency"] - control
            sign = "+" if difference >= 0 else "-"
            library = "CCMath" if variant["library"] == BASELINE else variant["library"]
            deltas.append(f"{library} {sign}{number(abs(difference))} {unit}")

    return ", ".join(deltas) + " vs no-math control" if deltas else ""


def page_figure(source, name, group):
    measurement = source["measurement"]
    unit = source["unit"]
    cutoff = source["cutoff"]
    variants = sorted(group["variants"], key=lambda variant: library_order(variant["library"]))
    constant = group["constant"]
    reference = group.get("referenceLibrary", BASELINE)
    log_pair = workload_log_pair(variants, cutoff, reference)
    if log_pair is not None:
        main, slowdowns = log_pair
        separate = []
    else:
        main, separate = workload_panels(variants, cutoff, reference)
        slowdowns = None

    figure = plt.figure(figsize=(13 if separate else 12, 5.7), facecolor="white")
    precision = PRECISIONS.get(group["precision"], plot_label(group["precision"]))
    workload = plot_label(group["workload"]).replace("_", " ")
    heading = plot_label(group.get("label") or f"{name} | {precision} | {workload}")
    figure.text(.075, .939, heading, color=INK, fontsize=21, fontweight="bold", va="top")
    figure.text(.075, .854, group["difficulty"], color=MUTED, fontsize=10, va="top")
    ylabel = source.get("timingLabel") or timing_title(measurement, unit)
    left, bottom, width, height = .085, .2175, .875, .4842
    side_width = .785 * min(.60, max(.30, len(separate) / len(variants))) if separate else 0
    clipped = False
    if main:
        main_width = width - side_width - .09 if separate else width
        axis = figure.add_axes([left, bottom, main_width, height])
        if log_pair is not None:
            axis.set_title("Log scale", loc="left", fontsize=8.7, color=INK)

        clipped = bars(axis, [timing_observation(variant) for variant in main], ylabel, 15, constant,
                       slowdowns=slowdowns, log_scale=log_pair is not None)

    if separate:
        axis = figure.add_axes([left + width - side_width, bottom, side_width, height])
        title = ("Separate scale | raw batch time" if any(ratio is None for _, ratio in separate)
                 else f"Separate scale | at least {number(cutoff)}x slower")
        axis.set_title(title, loc="left", fontsize=8.7, color=INK)
        slowdowns = {variant["library"]: (ratio, positive(variant.get("matchedBaseline")))
                     for variant, ratio in separate if ratio is not None}
        clipped |= bars(axis, [timing_observation(variant) for variant, _ in separate], ylabel, 10, constant,
                        slowdowns=slowdowns)

    notes = ["Lower is better", statistic_label(source)]
    if slowdowns and any(paired for _, paired in slowdowns.values()):
        notes.append("* vs paired CCMath")

    if any(positive(variant.get("latencyStdDev")) for variant in variants):
        notes.append("Whiskers +/-1 SD" + (" (clipped)" if clipped else ""))

    if measurement != "Runtime":
        notes.append(control_deltas(variants, unit))

    figure.text(.085, .035, " | ".join(note for note in notes if note), color=MUTED, fontsize=8.5)
    compiler = compiler_label(source, compact=True)
    if compiler:
        figure.text(.96, .035, compiler, color=MUTED, fontsize=8.5, ha="right")

    if source.get("cpus"):
        cpus = " | ".join(source.get("cpus", ()))
        context = " | ".join(part for part in (source.get("testbed"), cpus) if part)
        figure.text(.085, .063, plot_label(context), color=MUTED, fontsize=8.5)
        figure.text(.96, .063, "GitHub Actions run", color=color(BASELINE), fontsize=8.5, ha="right",
                    url=source.get("runUrl"))

    return figure


def summary_panel(figure, bounds, samples, pooled, ylabel, constant, outliers, average, ratio=False):
    observations = [(library, average(samples[library]), len(samples[library]), None, None)
                    for library in sorted(samples, key=library_order) if not (ratio and library == BASELINE)]
    if pooled:
        observations.append(("All cases", average(pooled), len(pooled), None, None))

    if not observations:
        axis = figure.add_axes(bounds)
        axis.set_axis_off()
        return

    main, separate = [], []
    for observation in observations:
        panel = separate if observation[0] in outliers else main
        panel.append(observation)

    if not main or not separate:
        bars(figure.add_axes(bounds), observations, ylabel, 10, constant, ratio)
        return

    left, bottom, width, height = bounds
    separate_fraction = min(.48, max(.22, len(separate) / len(observations)))
    main_width = width * (1 - separate_fraction) - .043
    separate_width = width * separate_fraction
    bars(figure.add_axes([left, bottom, main_width, height]), main, ylabel, 10, constant, ratio)
    separate_axis = figure.add_axes([left + width - separate_width, bottom, separate_width, height])
    separate_axis.set_title("Separate scale", fontsize=8.5, loc="left", color=INK)
    bars(separate_axis, separate, "", 10, constant, ratio)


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
        raw_bounds = [left, .60 if has_comparison else .40, width, .193 if has_comparison else .39]
        ylabel = source.get("timingLabel") or f"Time ({unit})"
        summary_panel(figure, raw_bounds, raw[difficulty], difficulty_pool, ylabel, constant, raw_outliers, average)
        if has_comparison:
            summary_panel(figure, [left, .28, width, .193], peer_ratios, (), "vs matched CCMath (x)",
                          constant, ratio_outliers, average, ratio=True)

    if pooled:
        aggregate = f"{statistic_name} across all cases {number(average(pooled))} {unit} (n={len(pooled):,})"
        figure.text(.075, .173, aggregate, color=INK, fontsize=10.5, va="bottom")

    if measurement == "Runtime":
        inputs = source.get("inputLabel", "4,096 seeded inputs")
        method = f"{inputs} | warmup | {source.get('repetitions')} interleaved repetitions"
    else:
        inputs = "input types" if runtime_compile else "literals"
        method = f"Same compiler flags and {inputs}. Warmup plus {source.get('repetitions')} alternating compiles."

    figure.text(.075, .140, method, color=MUTED, fontsize=8.6, va="top")
    if source.get("explicitPaths"):
        references = {group["referenceLibrary"] for _, group in groups}
        reference_note = ("Ratios vs CCMath compiler builtin or CCMath generic when builtin is unavailable"
                          if len(references) > 1 else "Ratios vs " + ", ".join(references))
        figure.text(.075, .122, reference_note, color=MUTED, fontsize=8.6, va="top")
    notes = ["Equal-weight arithmetic mean of case means" if statistic_name == "Mean" else "Median of case medians"]
    if measurement == "Runtime" and any(group["constant"] or
                                        any(variant["library"] == "CCMath generic" for variant in group["variants"])
                                        for _, group in groups):
        notes.append("(constant) marks a constexpr-capable path")

    if any(RUNTIME_CONTROLS.intersection(samples) for samples in raw.values()):
        notes.append(f"{statistic_name} across all cases excludes controls")

    footer(figure, source, " | ".join(notes))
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
    plt.rcParams.update({"font.family": "DejaVu Sans", "pdf.fonttype": 42, "axes.unicode_minus": False})
    with TemporaryDirectory(dir=output.parent) as folder:
        unmarked = Path(folder) / "unmarked.pdf"
        marked = Path(folder) / "marked.pdf"
        bookmarks = {}
        with PdfPages(unmarked, metadata={
            "Title": f"CCMath library comparisons | {measurement} | {statistic or 'median'}",
            "Subject": plot_label(source.get("testbed", "")),
        }) as pdf:
            for name, group in groups:
                if detail_workloads is not None and group["workload"] not in detail_workloads:
                    continue

                if not any(variant["library"] not in CCMATH for variant in group["variants"]):
                    continue

                bookmarks.setdefault(name, pdf.get_pagecount())
                figure = page_figure(source, name, group)
                pdf.savefig(figure)
                plt.close(figure)

            summary_page = pdf.get_pagecount()
            figure = summary_figure(source, groups)
            pdf.savefig(figure)
            plt.close(figure)

        writer = PdfWriter(clone_from=PdfReader(unmarked))
        for name, page in bookmarks.items():
            writer.add_outline_item(title=name, page_number=page)

        writer.add_outline_item(title=f"Benchmark {statistic or 'median'}s", page_number=summary_page)
        writer.page_mode = "/UseOutlines"
        with marked.open("wb") as stream:
            writer.write(stream)

        marked.replace(output)

    return bookmarks, summary_page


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
    render(source, args.output, args.cutoff, constants, args.preview_workload)


if __name__ == "__main__":
    main()

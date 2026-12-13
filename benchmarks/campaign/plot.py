import argparse
import csv
import hashlib
import json
import math
import tempfile
import textwrap
from collections import defaultdict
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
from matplotlib.colors import Normalize, SymLogNorm
from matplotlib.text import Text
from matplotlib.ticker import FuncFormatter, MaxNLocator

from function_labels import function_label
from public_api import expected_coverage


VARIANTS = {
    "ccmath_generic": "CCMath generic (constant)", "ccmath_old": "Baseline reference (generic)",
    "ccmath_improved": "Comparison reference (generic)", "gcem": "GCEM", "boost_math": "Boost.Math",
    "mpfr": "MPFR", "amd_libm": "AMD LibM", "arm_libm": "Arm Optimized Routines", "openlibm": "OpenLibm",
    "intel_libm": "Intel DPC++ LibM", "musl": "musl",
    "llvm_libc": "LLVM libc", "glibc_libm": "GNU libm", "core_math": "CORE-MATH",
    "std": "Standard library",
    "libmvec_sse2": "libmvec SSE2", "libmvec_avx2": "libmvec AVX2",
    "libmvec_avx512": "libmvec AVX-512", "auto_noerrno": "Auto, no math errno",
    "auto_fast": "Auto, fast math", "add_control": "Addition control",
    "boost_integer": "Boost.Math integer", "gcem_integer": "GCEM integer",
    "multiply": "Multiplication chain",
}
CCMATH_PATHS = ("ccmath_generic",)
HIDDEN_VARIANTS = {"ccmath_public", "ccmath_improved_public", "ccmath_builtin", "builtin"}
WORKLOADS = {
    "ordinary": "Ordinary powers", "large_exponents": "Large exponents",
    "wide_range": "Wide range", "integer_exponents": "Runtime integer-valued exponents",
    "fixed_3": "Fixed power 3", "fixed_7": "Fixed power 7",
    "accuracy_edges": "General edges", "fixed_3_edges": "Power 3 edges",
    "fixed_7_edges": "Power 7 edges",
}
PRECISIONS = {"f32": "binary32", "f64": "binary64", "ld": "long double"}
FAMILIES = {"basic": "Basic arithmetic", "compare": "Classification & comparison", "expo": "Exponentials & logarithms",
            "fmanip": "Floating-point manipulation", "misc": "Gamma & interpolation",
            "nearest": "Rounding", "power": "Powers & roots", "trig": "Trigonometry"}

BLUE = "#0072B2"
ORANGE = "#C45100"
INK = "#172A3A"
MUTED = "#465A69"
GRID = "#DBE3E9"


def change_color(value):
    if value == 0:
        return MUTED

    return BLUE if value < 0 else ORANGE


def display(key, names):
    return names.get(key, key.replace("_", " "))


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def require(condition, message):
    if not condition:
        raise ValueError(message)


def load_campaign(directory):
    paths = {
        "host": "host.json", "plan": "plan.json", "run": "run.json",
        "summary": "analysis/summary.json",
        "model": "model.json", "validation": "validation-manifest.json",
    }
    campaign, inputs = {}, {}
    for key, path in paths.items():
        contents = (directory / path).read_bytes()
        inputs[path] = hashlib.sha256(contents).hexdigest()
        campaign[key] = json.loads(contents)

    checksums = [(paths["summary"], "analysis/summary.sha256")]
    accuracy = None
    if campaign["model"].get("comparisons_enabled", True):
        contents = (directory / "accuracy.json").read_bytes()
        accuracy = json.loads(contents)
        inputs["accuracy.json"] = hashlib.sha256(contents).hexdigest()
        checksums.append(("accuracy.json", "accuracy.json.sha256"))

    campaign["accuracy"] = accuracy
    for path, sidecar in checksums:
        checksum = (directory / sidecar).read_bytes()
        require(checksum == f"{inputs[path]}\n".encode("ascii"), f"{path}: producer checksum differs")
        inputs[sidecar] = hashlib.sha256(checksum).hexdigest()

    plan, summary = campaign["plan"], campaign["summary"]
    run = campaign["run"]
    blocks = list(range(1, plan["blocks"] + 1))
    require(run["status"] == "complete" and run["completed_blocks"] == blocks, f"{directory}: incomplete timing run")
    require(run["plan_sha256"] == inputs["plan.json"], "Acquisition plan digest differs")
    require(summary["run_sha256"] == inputs["run.json"], "Acquisition record changed after analysis")
    require(plan["phase"] == summary["phase"] and plan["blocks"] == summary["blocks"],
            "Analysis phase or block count differs from the plan")
    if plan["phase"] == "confirmatory":
        members = sorted(plan["family_members"])
        family = summary["family"]
        member = plan["family_member"]
        require(member in members and summary["family_member"] == member and summary["family_members"] == plan["family_members"] and
                family["members"] == members, "Analysis family differs from the frozen plan")
        plans = family["plan_sha256"]
        require(len(plans) == len(members) == len(set(plans)) and plans[members.index(member)] == inputs["plan.json"],
                "Analysis family plan digests differ")

    observations_file = "analysis/observations.csv"
    observations = (directory / observations_file).read_bytes()
    inputs[observations_file] = hashlib.sha256(observations).hexdigest()
    inputs["corpus.json"] = digest(directory / "corpus.json")
    for key, field in (("host", "host_sha256"), ("model", "model_sha256"), ("validation", "validation_manifest_sha256")):
        require(inputs[paths[key]] == plan[field], f"{paths[key]} changed after plan was frozen")

    require(inputs["plan.json"] == summary["plan_sha256"], "Analysis plan digest differs")
    require(inputs["corpus.json"] == plan["corpus_manifest_sha256"], "Corpus differs from the plan")
    require(inputs[observations_file] == summary["observations_sha256"], "Observation digest differs")
    names = {f"block-{block:04d}.json" for block in blocks}
    require(set(summary["raw_sha256"]) == names == {path.name for path in (directory / "raw").glob("block-*.json")},
            "Raw measurement files differ from plan")
    require(set(run["raw_sha256"]) == {f"raw/{name}" for name in names}, "Acquisition block inventory differs")
    for name, checksum in summary["raw_sha256"].items():
        path = f"raw/{name}"
        inputs[path] = digest(directory / path)
        require(inputs[path] == checksum == run["raw_sha256"][path], f"{path}: raw timing digest differs")

    planned = {group["id"]: group for group in plan["groups"]}
    require({g["id"] for g in summary["groups"]} == set(planned), "Analysis groups differ from plan")
    validated = {}
    if accuracy is not None:
        require(accuracy["complete"] is True, f"{directory}: incomplete accuracy validation")
        require(accuracy["binary_sha256"] == plan["binary_sha256"], "Accuracy and timing binaries differ")
        require(inputs["plan.json"] == accuracy["plan_sha256"] and
                inputs["corpus.json"] == accuracy["corpus_manifest_sha256"] and
                inputs["validation-manifest.json"] == accuracy["validation_manifest_sha256"],
                "Accuracy results were produced for a different campaign")
        validated = {(r["precision"], r["workload"], r["variant"]): r for r in accuracy["rows"]}
        require(len(validated) == len(accuracy["rows"]), "Duplicate accuracy rows")
        expected = expected_coverage(campaign["model"]["cases"])
        require(set(validated) == {(p, w, v) for (p, w), variants in expected.items() for v in variants},
                "Incomplete validation coverage for timed and edge cases")

    samples = campaign["validation"]
    for (precision, workload, variant), row in validated.items():
        stem = f"{precision}_{workload}"
        require(row["input_sha256"] == samples["inputs"][f"{stem}.inputs.bin"] and
                row["output_sha256"] == samples["outputs"][f"{stem}.{variant}.outputs.bin"],
                f"Validation digest differs for {stem}/{variant}")
        for channel in row.get("channels", []):
            require(channel["sha256"] == samples["outputs"][channel["file"]],
                    f"Validation channel digest differs for {channel['file']}")

    for group in summary["groups"]:
        design = planned[group["id"]]
        require({t["implementation"] for t in group["timings"]} ==
                {c["implementation"] for c in design["cases"]}, "Timing implementations differ from plan")
        for timing in group["timings"]:
            key = (group["precision"], group["workload"], timing["implementation"])
            stem = f"{key[0]}_{key[1]}"
            require(samples["inputs"].get(f"{stem}.inputs.bin") == design["corpus_sha256"] and
                    f"{stem}.{key[2]}.outputs.bin" in samples["outputs"], f"Missing timed corpus or output for {key}")
            if accuracy is not None:
                require(key in validated and validated[key]["scope"] == "timed", f"Missing timed accuracy results for {key}")

            require(math.isfinite(timing["mean_ns"]) and timing["mean_ns"] > 0,
                    f"Invalid elapsed time for {key}")

    series = defaultdict(list)
    for row in csv.DictReader(observations.decode("utf-8").splitlines()):
        series[row["group"], row["implementation"]].append((int(row["block"]), float(row["ns_per_result"])))

    for group in summary["groups"]:
        for timing in group["timings"]:
            points = series[group["id"], timing["implementation"]]
            points.sort()
            require([b for b, _ in points] == blocks,
                    f"Incomplete temporal series for {group['id']}, {timing['implementation']}")
            observed_mean = math.fsum(value for _, value in points) / len(points)
            require(math.isclose(timing["mean_ns"], observed_mean, rel_tol=1e-12),
                    f"Mean differs from observations for {group['id']}, {timing['implementation']}")

    cases = campaign["model"]["cases"]
    extension_cases = [case for case in cases if case.get("symbol", "").startswith("ccm::ext::")]
    if extension_cases:
        excluded = expected_coverage(extension_cases)
        summary["groups"] = [g for g in summary["groups"] if (g["precision"], g["workload"]) not in excluded]
        require(summary["groups"], "No public math workloads in this campaign")

        if accuracy is not None:
            accuracy["rows"] = [r for r in accuracy["rows"] if (r["precision"], r["workload"]) not in excluded]

    campaign["cases"] = {(c["precision"], c["workload"], c["variant"]): c for c in cases}
    campaign["series"] = series
    campaign["source_hashes"] = inputs
    return campaign


def frame(campaign, title, subtitle, rows=1, columns=1, group=None, **options):
    plan, host = campaign["plan"], campaign["host"]
    compiler = str(host["compiler"]).splitlines()[0]
    blocks = "1 block" if plan["blocks"] == 1 else f"{plan['blocks']} blocks"
    fig, axes = plt.subplots(rows, columns, figsize=(13.4, 8), layout="constrained", squeeze=False, **options)
    fig.get_layout_engine().set(rect=(0.029, 0.11, 0.942, 0.75), h_pad=0.10, w_pad=0.14)
    if profile := campaign.get("input_profile"):
        title = f"{profile}: {title}"

    if group is not None:
        symbol = next((t["symbol"] for t in group["timings"] if t.get("symbol")), "")
        fig.set_label(f"{profile}: {symbol}" if profile and symbol else symbol)

    fig.text(0.038, 0.935, title, fontsize=18.5, weight="bold", color=INK)
    fig.text(0.038, 0.894, subtitle, fontsize=8.5, color=MUTED)

    cpu = host["cpu_model"] or host["machine"]
    phase = plan["phase"].capitalize()
    if campaign["model"].get("timing_backend") == "google_benchmark":
        phase = f"Native {plan['phase']}"
    fig.text(0.038, 0.031, f"{phase}, {blocks}   /   {cpu}   /   {compiler}", fontsize=7.5, color=MUTED)
    return fig, axes


def clean_axis(ax, grid_axis="x"):
    ax.spines[:].set_visible(False)
    ax.tick_params(axis="both", which="both", length=0, pad=5)
    ax.grid(axis=grid_axis, color=GRID, linewidth=0.8)
    ax.set_axisbelow(True)


def interval(ax, bounds, y, color):
    if bounds is not None:
        low, high = bounds
        ax.hlines(y, low, high, color=color, linewidth=1.4)
        ax.plot([low, high], [y, y], linestyle="none", marker="|", color=color, markersize=6)


def value_column(ax, labels, heading=None):
    column = ax.secondary_yaxis("right")
    column.set_yticks(range(len(labels)), labels)
    column.spines[:].set_visible(False)
    column.tick_params(length=0, pad=5, labelsize=9, colors=INK)
    if heading:
        ax.text(1.005, 1.012, heading, transform=ax.transAxes, size=8,
                weight="bold", color=MUTED, va="bottom")


def format_tick(value, _position):
    if abs(value) >= 1000:
        return f"{value / 1000:g}k"

    return f"{value:g}"


def variant_name(group, key):
    if key == "std" and "symbol" in group["timings"][0]:
        return next(t["category"] for t in group["timings"] if t["implementation"] == key)

    return display(key, VARIANTS)


def bounds(values):
    low, high = min(0.0, min(values)), max(0.0, max(values))
    width = max(high - low, 1e-9)
    return (low - width * 0.06 if low < 0 else 0), high + width * 0.06


def timing_panel(group, slow=False):
    timings = group["timings"]
    times = {item["implementation"]: item["mean_ns"] for item in timings}
    baseline = next((times[name] for name in CCMATH_PATHS if name in times), None)
    if baseline is None:
        return [] if slow else timings

    return [item for item in timings if (item["mean_ns"] >= 10 * baseline) == slow]


def shared_limits(campaigns, workload, field, ci, *, slow=False):
    values = []
    for campaign in campaigns:
        for group in campaign["summary"]["groups"]:
            if group["workload"] != workload:
                continue

            items = timing_panel(group, slow) if field == "mean_ns" else group["contrasts"]
            for item in items:
                values.append(item[field])
                if item[ci] is not None:
                    values.extend(item[ci])

    return bounds(values) if values else None


def estimates(campaign, campaigns, group, *, slow=False):
    workload = group["workload"]
    subtitle = "Whiskers show pointwise 95% bootstrap intervals."
    if campaign["summary"]["blocks"] == 1:
        subtitle = "One block gives no interval estimate."

    subtitle += f" {group['timings'][0]['items_per_iteration']:,} results per batch."
    if slow:
        subtitle += " Times at least 10x the matching CCMath time, on a separate scale."
    elif timing_panel(group, slow=True):
        subtitle += " Peers at 10x the CCMath time or higher appear in the next chart."

    contrasts = [] if slow else group["contrasts"]
    fig, axes = frame(campaign, signature(campaign, group), subtitle, columns=2 if contrasts else 1, group=group)
    ax = axes[0, 0]
    timings = timing_panel(group, slow)
    ax.set_yticks(range(len(timings)), [variant_name(group, t["implementation"]) for t in timings])
    for y, item in enumerate(timings):
        ax.barh(y, item["mean_ns"], color=BLUE, height=0.64)
        interval(ax, item["ci_ns"], y, INK)

    _, high = shared_limits(campaigns, workload, "mean_ns", "ci_ns", slow=slow)
    ax.set_xlim(0, high)
    ax.xaxis.set_major_formatter(FuncFormatter(format_tick))
    ax.invert_yaxis()
    value_column(ax, [f"{t['mean_ns']:.3g}" for t in timings])
    clean_axis(ax)
    ax.set_title("Mean time per result (slower implementations)" if slow else "Mean time per result",
                 loc="left", weight="bold")
    ax.set_xlabel("Nanoseconds (lower is better)")

    if contrasts:
        changes = axes[0, 1]
        labels = [f"{variant_name(group, c['candidate'])} / {variant_name(group, c['reference'])}" for c in contrasts]
        changes.set_yticks(range(len(contrasts)), labels, fontsize=8.5)
        for y, item in enumerate(contrasts):
            color = change_color(item["change_pct"])
            interval(changes, item["ci_pct"], y, INK)
            changes.plot(item["change_pct"], y, "o", markeredgecolor=color,
                         markerfacecolor=color if item["test"] else "white", markersize=5)

        low, high = shared_limits(campaigns, workload, "change_pct", "ci_pct")
        changes.xaxis.set_major_locator(MaxNLocator(nbins=5))
        changes.set_xlim(max(low, -100), high)
        changes.xaxis.set_major_formatter(FuncFormatter(format_tick))
        changes.axvline(0, color=MUTED, linewidth=1, zorder=1)
        changes.invert_yaxis()
        value_column(changes, [">-100%" if -100 < c["change_pct"] < -99.95 else f"{c['change_pct']:+,.1f}%" for c in contrasts])
        clean_axis(changes)
        changes.set_xlabel("Change in time (%, lower is better for the candidate)")
        changes.set_title("Change versus reference", loc="left", weight="bold")
        fig.text(0.038, 0.07, "Negative is faster. Filled points mark planned tests, open points mark descriptive comparisons.",
                 fontsize=8, color=MUTED)

    return fig


def chronological(campaign, group):
    timings = group["timings"]
    blocks = campaign["plan"]["blocks"]
    for start in range(0, len(timings), 12):
        selected = timings[start:start + 12]
        columns = min(3, len(selected))
        rows = math.ceil(len(selected) / columns)
        title = f"Measurement blocks for {signature(campaign, group)}"
        subtitle = "Lower is better. Dashed lines mark the mean across blocks."
        fig, axes = frame(campaign, title, subtitle, rows, columns, group=group, sharex=True)
        for ax, timing in zip(axes.flat, selected):
            points = campaign["series"][group["id"], timing["implementation"]]
            block_ids, elapsed = zip(*points)
            ax.axhline(timing["mean_ns"], color=MUTED, linestyle="--", linewidth=1)
            ax.plot(block_ids, elapsed, color=BLUE, marker="o", markersize=3.5, linewidth=1.3)
            ax.set_xlim(0.5, blocks + 0.5)
            ax.xaxis.set_major_locator(MaxNLocator(integer=True, nbins=5))
            ax.yaxis.set_major_locator(MaxNLocator(nbins=3))
            ax.ticklabel_format(axis="y", useOffset=False)
            ax.set_title(variant_name(group, timing["implementation"]), fontsize=10, loc="left", weight="bold")
            clean_axis(ax, "y")
            if ax.get_subplotspec().is_first_col():
                ax.set_ylabel("ns / result")

            if ax.get_subplotspec().is_last_row():
                ax.set_xlabel("Block")

        for ax in list(axes.flat)[len(selected):]:
            ax.set_axis_off()

        yield fig


def sensitivity(campaign, comparisons):
    for start in range(0, len(comparisons), 9):
        selected = comparisons[start:start + 9]
        fig, axes = frame(campaign, "Paired differences under temporal resampling",
                          "Pointwise 95% intervals. Negative values favor the candidate.",
                          columns=2, gridspec_kw={"width_ratios": [3.3, 1]})
        ax, table = axes[0]
        cases = []
        for y, (group, contrast) in enumerate(selected):
            cases.append(f"{signature(campaign, group)}\n"
                         f"{variant_name(group, contrast['candidate'])} / {variant_name(group, contrast['reference'])}")
            series = [
                ("Independent blocks", contrast["difference_ci_ns"], BLUE, "o"),
                ("Consecutive 3", contrast["moving_difference_ci_ns"]["3"], ORANGE, "s"),
                ("Consecutive 5", contrast["moving_difference_ci_ns"]["5"], "#77558D", "^"),
            ]
            for n, (label, ci, color, marker) in enumerate(series):
                if ci is None:
                    continue

                position = y + (n - 1) * 0.18
                interval(ax, ci, position, color)
                ax.plot(contrast["difference_ns"], position, marker, color=color, markersize=4,
                        label=label if label not in ax.get_legend_handles_labels()[1] else None)

            adjusted = contrast["p_holm"]
            table.text(0.2, y, "n/a" if adjusted is None else f"{adjusted:.3g}", ha="center", va="center")
            table.text(0.72, y, contrast["direction"] or "n/a", ha="center", va="center")

        ax.set_yticks(range(len(cases)), cases, fontsize=8.5)
        ax.set_ylim(len(cases) - 0.5, -0.5)
        ax.axvline(0, color=MUTED, linewidth=1, zorder=1)
        ax.set_xlabel("Mean time difference (ns / result, lower is better for the candidate)")
        clean_axis(ax)
        ax.legend(loc="lower left", bbox_to_anchor=(0, 1), ncols=3, frameon=False, fontsize=8)
        table.set_ylim(ax.get_ylim())
        table.set_axis_off()
        for x, title in ((0.2, "Holm p"), (0.72, "Direction")):
            table.text(x, 1.02, title, transform=table.transAxes, ha="center", va="bottom",
                       weight="bold", fontsize=10)

        fig.text(0.038, 0.07, "Direction requires Holm p < 0.05 and agreement across all three intervals.",
                 fontsize=8, color=MUTED)
        yield fig


def heatmap(campaign, title, subtitle, row_names, column_names, values, labels, norm, palette, scale):
    fig, axes = frame(campaign, title, subtitle)
    ax = axes[0, 0]
    cmap = matplotlib.colormaps[palette].copy()
    cmap.set_bad("#E1E6EA")
    image = ax.imshow(np.ma.masked_invalid(values), cmap=cmap, norm=norm, aspect="auto", interpolation="nearest")
    ax.set_yticks(range(len(row_names)), [display(name, VARIANTS) for name in row_names], fontsize=10)
    ax.set_xticks(range(len(column_names)), column_names, fontsize=9.5)
    ax.xaxis.tick_top()
    ax.tick_params(which="both", length=0, pad=6)
    ax.spines[:].set_visible(False)
    ax.set_xticks(np.arange(len(column_names) + 1) - 0.5, minor=True)
    ax.set_yticks(np.arange(len(row_names) + 1) - 0.5, minor=True)
    ax.grid(which="minor", color="white", linewidth=0.9)

    for (i, j), label in np.ndenumerate(labels):
        value = values[i, j]
        color = MUTED
        if np.isfinite(value):
            rgb = np.array(cmap(norm(value))[:3])
            linear = np.where(rgb <= 0.04045, rgb / 12.92, ((rgb + 0.055) / 1.055) ** 2.4)
            luminance = linear @ [0.2126, 0.7152, 0.0722]
            color = "black" if (luminance + 0.05) / 0.05 >= 1.05 / (luminance + 0.05) else "white"

        ax.text(j, i, label, ha="center", va="center", color=color, fontsize=9.5)

    cbar = fig.colorbar(image, ax=ax, shrink=0.82, pad=0.018, aspect=28)
    cbar.outline.set_visible(False)
    cbar.ax.tick_params(length=3, labelsize=9)
    cbar.set_label(scale)
    return fig


def timing_matrix(campaign, precision, groups, scale):
    variants = list(dict.fromkeys(t["implementation"] for g in groups for t in g["timings"]))
    values = np.full((len(variants), len(groups)), np.nan)
    labels = np.full(values.shape, "n/a", dtype=object)
    for j, group in enumerate(groups):
        for timing in group["timings"]:
            i = variants.index(timing["implementation"])
            value = timing["mean_ns"]
            values[i, j], labels[i, j] = value, f"{value:.3g}"

    columns = [textwrap.fill(signature(campaign, g), 22, break_long_words=False) if any(t.get("symbol") for t in g["timings"])
               else textwrap.fill(display(g["workload"], WORKLOADS), 14) for g in groups]
    return heatmap(campaign, f"Elapsed time by workload ({display(precision, PRECISIONS)})",
                   "Dash = unmeasured.", variants, columns, values, labels, scale, "Blues",
                   "Mean ns / result (lower is better)")


def accuracy_matrices(campaign, precision, rows, limits):
    variants = list(dict.fromkeys(r["variant"] for r in rows))
    workloads = list(dict.fromkeys(r["workload"] for r in rows))
    counts = {r["workload"]: r["count"] for r in rows}
    columns = [f"{textwrap.fill(display(w, WORKLOADS), 11)}\nn={counts[w]:,}" for w in workloads]
    reference = campaign["accuracy"]["reference"]
    oracle = reference["version"]
    if not oracle.startswith(reference["library"]):
        oracle = f"{reference['library']} {oracle}"

    for metric in ("max_ulp", "exact", "classification"):
        values = np.full((len(variants), len(workloads)), np.nan)
        labels = np.full(values.shape, "n/a", dtype=object)
        for row in rows:
            i, j = variants.index(row["variant"]), workloads.index(row["workload"])
            if metric == "max_ulp":
                distance = row["max_ulp"]
                if distance is not None:
                    values[i, j] = distance
                    labels[i, j] = str(distance) if distance < 100000 else f"{distance:.2g}"
                else:
                    labels[i, j] = "n/a"
            elif metric == "exact":
                exact = row.get("all_outputs_exact", row["exact"])
                compared = row["count"] - row.get("without_reference", 0)
                if not compared:
                    labels[i, j] = "n/a"
                    continue

                pct = 100 * exact / compared
                values[i, j] = pct
                labels[i, j] = "100" if exact == compared else f"{pct:.4g}"
                if pct < 100 and labels[i, j] == "100":
                    labels[i, j] = "<100"
            else:
                classes = row["classification_mismatches"]
                zeros = row["signed_zero_mismatches"]
                values[i, j] = classes + zeros
                labels[i, j] = f"{classes}/{zeros}"

        if metric == "max_ulp":
            title, scale, palette = "Maximum finite ULP distance", "ULP steps (lower is better)", "Oranges"
            subtitle = f"Finite results of matching class against {oracle}."
            norm = SymLogNorm(linthresh=1, vmin=0, vmax=limits[metric])
        elif metric == "exact":
            title, scale, palette = "Exact agreement", "Exact agreement (%) (higher is better)", "Oranges_r"
            subtitle = f"Comparable inputs matching {oracle} on every output."
            norm = Normalize(0, 100)
        else:
            title, scale, palette = "Class and signed-zero mismatches", "Total mismatches (lower is better)", "Oranges"
            subtitle = f"Class / signed-zero counts against {oracle}. Dash = unmeasured."
            norm = SymLogNorm(linthresh=1, vmin=0, vmax=limits[metric])

        yield metric, heatmap(campaign, f"{title} ({display(precision, PRECISIONS)})", subtitle, variants, columns, values, labels, norm, palette, scale)


def path_inventory(campaign, groups, reference, implementation):
    records = []
    for group in groups:
        timing = next((t for t in group["timings"] if t["implementation"] == implementation), None)
        if timing is None:
            continue

        case = campaign["cases"].get((group["precision"], group["workload"], implementation), timing)
        contrast = next((c for c in group["contrasts"] if c["candidate"] == implementation and c["reference"] == reference), None)
        records.append((case.get("family", "standard"), group, timing, contrast))

    return records


def signature(campaign, group):
    workload, precision = group["workload"], group["precision"]
    case = campaign["cases"].get((precision, workload, "ccmath_public"), {})
    symbol = case.get("symbol") or next((t["symbol"] for t in group["timings"] if t.get("symbol")), None)
    if symbol:
        if case.get("input_types") and case.get("output_types"):
            return function_label(symbol, workload, case["input_types"], case["output_types"])
        return symbol

    return f"{display(workload.removesuffix('_ordinary'), WORKLOADS)} ({display(precision, PRECISIONS)})"


def time_ratio(entry):
    _, group, timing, contrast = entry
    reference = next(t for t in group["timings"] if t["implementation"] == contrast["reference"])
    return timing["mean_ns"] / reference["mean_ns"]


def path_overview(campaign, inventory, reference, implementation):
    families = sorted({family for family, _, _, _ in inventory})
    comparisons = sum(contrast is not None for _, _, _, contrast in inventory)
    title = f"{display(implementation, VARIANTS)} runtime"
    subtitle = f"Each dot represents one of {len(inventory):,} typed workloads"
    if reference:
        peer = "the declared reference" if reference == "std" else display(reference, VARIANTS)
        subtitle += f", {comparisons:,} shared with {peer}"

    fig, axes = frame(campaign, title, subtitle + ". Diamonds mark the median within each function family.", columns=2 if reference else 1)
    elapsed = axes[0, 0]
    elapsed_labels, ratio_labels = [], []
    slowest = sorted(inventory, key=lambda entry: entry[2]["mean_ns"], reverse=True)[:2]
    highlighted = {entry[1]["id"] for entry in slowest}
    for y, family in enumerate(families):
        subset = [entry for entry in inventory if entry[0] == family]
        times = [row[2]["mean_ns"] for row in subset]
        ratios = [time_ratio(row) for row in subset if row[3] is not None]
        elapsed_labels.append(f"{np.median(times):.3g}")
        ratio_labels.append(f"{np.median(ratios):.3g}x" if ratios else "n/a")
        panels = [(elapsed, times, BLUE)]
        if reference:
            panels.append((axes[0, 1], ratios, [change_color(v - 1) for v in ratios]))

        for ax, values, color in panels:
            if not values:
                continue

            positions = y + 0.48 * ((np.arange(len(values)) * 0.61803398875 + 0.5) % 1 - 0.5)
            ax.scatter(values, positions, s=16, alpha=0.67, color=color, linewidths=0)
            ax.scatter(np.median(values), y, marker="D", s=44, color=INK, edgecolor="white", linewidths=1, zorder=3)
            if ax is elapsed:
                for row, value, position in zip(subset, values, positions):
                    if row[1]["id"] in highlighted:
                        ax.scatter(value, position, s=52, facecolors="none", edgecolors=ORANGE, linewidths=1, zorder=4)

    for ax in axes[0]:
        ax.set_yticks(range(len(families)), [display(family, FAMILIES) for family in families])
        ax.set_ylim(len(families) - 0.5, -0.5)
        clean_axis(ax)

    elapsed.set_xlim(left=0)
    elapsed.xaxis.set_major_formatter(FuncFormatter(format_tick))
    elapsed.set_xlabel("Mean elapsed time per result (ns, lower is better)")
    value_column(elapsed, elapsed_labels, "Median (ns/result)")
    extremes = [f"{signature(campaign, group).split(' returns ')[0]}  {timing['mean_ns']:.3g} ns"
                for _, group, timing, _ in slowest]
    fig.text(0.038, 0.084, "Slowest calls (circled)    " + "     /     ".join(extremes),
             fontsize=8.5, color=INK)

    if reference:
        change = axes[0, 1]
        change.axvline(1, color=MUTED, linewidth=1, zorder=1)
        change.set_xlim(left=0)
        change.xaxis.set_major_formatter(FuncFormatter(format_tick))
        change.set_yticklabels([])
        change.set_xlabel(f"CCMath time / {peer} time (lower is better for CCMath)")
        value_column(change, ratio_labels, "Median ratio")
        fig.text(0.038, 0.058, "Below 1, CCMath is faster.", fontsize=8, color=MUTED)

    return fig


def largest_changes(campaign, ranked, peer, implementation):
    intervals = "Whiskers are pointwise 95% intervals." if campaign["plan"]["blocks"] > 1 else "One block gives no interval estimate."
    peer_label = "declared reference" if peer == "std" else display(peer, VARIANTS)
    title = f"{display(implementation, VARIANTS)} versus {peer_label}"
    fig, axes = frame(campaign, title,
                      f"Largest timing differences by absolute log time ratio. {intervals}")
    ax = axes[0, 0]
    for y, entry in enumerate(ranked):
        contrast = entry[3]
        if contrast["ci_pct"] is not None:
            interval(ax, [1 + change / 100 for change in contrast["ci_pct"]], y, INK)

        ax.plot(time_ratio(entry), y, "o", color=change_color(contrast["change_pct"]), markersize=6)

    ax.set_yticks(range(len(ranked)), [signature(campaign, group) for _, group, _, _ in ranked], fontsize=9)
    ax.invert_yaxis()
    ax.set_xlim(left=0)
    ax.xaxis.set_major_formatter(FuncFormatter(format_tick))
    ax.axvline(1, linewidth=1, color=MUTED, zorder=1)
    value_column(ax, [f"{time_ratio(entry):.3g}x" for entry in ranked], "Time ratio")
    ax.set_xlabel(f"CCMath time / {peer_label} time (lower is better for CCMath)")
    clean_axis(ax)
    return fig


def drift_overview(campaign, groups):
    rows = [(group, t) for group in groups for t in group["timings"]]
    if campaign["plan"]["blocks"] < 2:
        return

    ranked = sorted(rows, key=lambda item: item[1]["time_order"]["sd_ns"] / item[1]["mean_ns"], reverse=True)
    selected = ranked[:5]
    median = ranked[len(ranked) // 2]
    if median not in selected:
        selected.append(median)

    title = "Elapsed time across measurement blocks"
    selection = f"The {min(5, len(ranked))} most variable series"
    if median in selected[5:]:
        selection += " and the median series (bottom right)"

    fig, axes = frame(campaign, title,
                      selection + ", ranked by standard deviation / mean. Lower times are better. "
                      "Dashed lines mark means. Each panel has its own scale.",
                      rows=2, columns=3)
    for ax, (group, timing) in zip(axes.flat, selected):
        points = campaign["series"][group["id"], timing["implementation"]]
        block_ids, ns = zip(*points)
        ax.axhline(timing["mean_ns"], color=MUTED, linestyle="--", linewidth=1)
        ax.plot(block_ids, ns, color=BLUE, marker="o", markersize=3.5, linewidth=1.3)
        label = signature(campaign, group)
        name, separator, types = label.partition("(")
        if separator:
            label = name.rstrip() + "\n" + separator + types
        label += "\n" + variant_name(group, timing["implementation"])

        ax.set_title(label, fontsize=9, loc="left")
        ax.set_xlabel("Block")
        ax.set_ylabel("ns / result")
        ax.xaxis.set_major_locator(MaxNLocator(integer=True, nbins=5))
        ax.yaxis.set_major_locator(MaxNLocator(nbins=4))
        ax.ticklabel_format(axis="y", useOffset=False)
        clean_axis(ax, "y")

    for ax in list(axes.flat)[len(selected):]:
        ax.set_axis_off()

    yield fig


def path_accuracy(campaign, inventory, scope, implementation):
    membership = {}
    for family, group, _, _ in inventory:
        workload = group["workload"]
        membership[group["precision"], workload if scope == "timed" else workload.removesuffix("_ordinary") + "_edges"] = family

    totals = defaultdict(lambda: [0, 0, 0, 0, 0, None, 0])
    for row in campaign["accuracy"]["rows"]:
        key = row["precision"], row["workload"]
        if row["scope"] != scope or row["variant"] != implementation or key not in membership:
            continue

        counts = totals[membership[key]]
        missing = row["without_reference"]
        counts[0] += row["count"] - missing
        counts[1] += row["output_mismatches"]
        counts[6] += missing
        for channel in row["channels"]:
            counts[2] += channel["classification_mismatches"]
            counts[3] += channel["signed_zero_mismatches"]
            counts[4] += channel["integer_mismatches"]
            if channel["max_ulp"] is not None:
                counts[5] = max(counts[5] or 0, channel["max_ulp"])

    if not totals:
        return None

    fig, axes = frame(campaign, f"{display(implementation, VARIANTS)} accuracy on {scope} inputs",
                      "Any output mismatch counts once per input. Table counts are per channel.",
                      columns=2, gridspec_kw={"width_ratios": [1.0, 1.6]})
    plot, table = axes[0]
    families = sorted(totals)
    percentages = []
    for y, family in enumerate(families):
        compared, differences, classes, zeros, integers, worst, missing = totals[family]
        if y % 2 == 0:
            for panel in (plot, table):
                panel.axhspan(y - 0.5, y + 0.5, color="#F2F5F7", linewidth=0, zorder=0)

        percentages.append(f"{100 * differences / compared:.3g}%" if compared else "n/a")
        if compared:
            plot.plot(100 * differences / compared, y, "o", color=ORANGE if differences else MUTED)

        fields = [f"{compared:,}", f"{classes:,}", f"{zeros:,}", f"{integers:,}",
                  "n/a" if worst is None else (f"{worst:,}" if worst < 100000 else f"{worst:.3g}"), f"{missing:,}"]
        for x, field in enumerate(fields):
            table.text(x + 0.32, y, field, ha="right", va="center", fontsize=10, color=INK)

    plot.set_yticks(range(len(families)), [display(family, FAMILIES) for family in families])
    plot.set_ylim(len(families) - 0.5, -0.5)
    plot.set_xscale("symlog", linthresh=0.1)
    plot.set_xlim(-0.01, 105)
    plot.set_xticks([0, 0.1, 1, 10, 100], ["0", "0.1", "1", "10", "100"])
    plot.set_xlabel("Comparable inputs with a mismatch (%, lower is better)")
    value_column(plot, percentages)
    clean_axis(plot)
    table.set_xlim(-0.55, 5.5)
    table.set_ylim(plot.get_ylim())
    table.set_axis_off()
    for x, header in enumerate(("Compared", "Class", "Signed zero", "Integer", "Max ULP", "No oracle")):
        table.text(x + 0.32, 1.015, header, ha="right", va="bottom", transform=table.get_xaxis_transform(), weight="bold", fontsize=9.5)

    fig.text(0.038, 0.07, "Maximum ULP covers finite outputs of matching class.", fontsize=8, color=MUTED)
    return fig


def chart_campaign(campaign):
    groups = []
    for group in campaign["summary"]["groups"]:
        timings = [t for t in group["timings"] if t["implementation"] not in HIDDEN_VARIANTS]
        if not timings:
            continue

        contrasts = [c for c in group["contrasts"] if HIDDEN_VARIANTS.isdisjoint((c["candidate"], c["reference"]))]
        groups.append(group | {"timings": timings, "contrasts": contrasts})

    accuracy = campaign["accuracy"]
    if accuracy is not None:
        accuracy = accuracy | {"rows": [r for r in accuracy["rows"] if r["variant"] not in HIDDEN_VARIANTS]}

    return campaign | {"summary": campaign["summary"] | {"groups": groups}, "accuracy": accuracy}


def pages(campaign, campaigns, workloads=(), symbols=()):
    groups = campaign["summary"]["groups"]
    detailed = bool(workloads or symbols)
    if detailed:
        groups = [g for g in groups if (not workloads or g["workload"] in workloads) and
                  (not symbols or any(t.get("symbol") in symbols for t in g["timings"]))]
        require(groups, "No measured groups match the requested selection")

    selected = {(g["precision"], g["workload"]) for g in groups}
    charts = chart_campaign(campaign)
    campaigns = [charts if other is campaign else chart_campaign(other) for other in campaigns]
    campaign = charts
    groups = [g for g in campaign["summary"]["groups"] if (g["precision"], g["workload"]) in selected]
    if not groups:
        return

    hard = [g for g in groups if g["workload"].endswith("_hard")]
    if not hard:
        yield from workload_pages(campaign, campaigns, groups, detailed)
        return

    common = [g for g in groups if not g["workload"].endswith("_hard")]
    if common:
        yield from workload_pages(campaign | {"input_profile": "Common inputs"}, campaigns, common, detailed)

    for kind, figure in workload_pages(campaign | {"input_profile": "Hard inputs"}, campaigns, hard, detailed, hard=True):
        yield f"hard-{kind}", figure


def workload_pages(campaign, campaigns, groups, detailed, hard=False):
    available_paths = {t["implementation"] for g in groups for t in g["timings"]}
    paths = [path for path in CCMATH_PATHS if path in available_paths]
    if paths and not detailed and len(groups) > 20 and all(any(t.get("symbol") for t in g["timings"]) for g in groups):
        references = campaign["model"].get("timing_references", ["std"])
        for path in paths:
            available = {c["reference"] for g in groups for c in g["contrasts"] if c["candidate"] == path}
            for ref in [key for key in references if key in available] or [None]:
                inventory = path_inventory(campaign, groups, ref, path)
                suffix = f"-{path}-{ref}" if ref and len(references) > 1 else f"-{path}"
                yield "runtime" + suffix, path_overview(campaign, inventory, ref, path)
                ranked = sorted((r for r in inventory if r[3]), key=lambda row: abs(math.log(time_ratio(row))),
                                reverse=True)[:12]
                if ranked:
                    yield "largest-changes" + suffix, largest_changes(campaign, ranked, ref, path)

                if campaign["plan"]["phase"] == "confirmatory":
                    for fig in sensitivity(campaign, [(g, c) for _, g, _, c in ranked if c["test"]][:9]):
                        yield "paired-sensitivity" + suffix, fig

            if campaign["accuracy"] is not None:
                for scope in ("timed",) if hard else ("timed", "edge"):
                    accuracy = path_accuracy(campaign, inventory, scope, path)
                    if accuracy is not None:
                        yield f"accuracy-{scope}-{path}", accuracy

        for fig in drift_overview(campaign, groups):
            yield "block-order", fig

        return

    scale = Normalize(0, max(t["mean_ns"] for g in groups for t in g["timings"]))
    accuracy = [r for c in campaigns if c["accuracy"] is not None for r in c["accuracy"]["rows"]]
    limits = {
        "max_ulp": max(1, max((r["max_ulp"] or 0 for r in accuracy), default=0)),
        "classification": max(1, max((r["classification_mismatches"] + r["signed_zero_mismatches"] for r in accuracy), default=0)),
    }

    pow_overview = not detailed and len(groups) > 8 and any(g["workload"] == "fixed_7" for g in groups)
    for precision in dict.fromkeys(g["precision"] for g in groups):
        matching = [g for g in groups if g["precision"] == precision]
        for start in range(0, len(matching), 7):
            yield "timing-overview", timing_matrix(campaign, precision, matching[start:start + 7], scale)

        for group in matching:
            if pow_overview and group["workload"] not in ("ordinary", "fixed_3", "fixed_7"):
                continue

            yield "estimates", estimates(campaign, campaigns, group)
            if timing_panel(group, slow=True):
                yield "slow-estimates", estimates(campaign, campaigns, group, slow=True)

            if not pow_overview:
                for fig in chronological(campaign, group):
                    yield "block-order", fig

        if campaign["accuracy"] is None:
            continue

        rows = [r for r in campaign["accuracy"]["rows"] if r["precision"] == precision]
        if detailed or campaign.get("input_profile"):
            chosen = {g["workload"] for g in matching}
            edges = {w.removesuffix("_ordinary") + "_edges" for w in chosen} if not hard else set()
            if chosen & {"ordinary", "large_exponents", "wide_range", "integer_exponents"}:
                edges.add("accuracy_edges")

            rows = [r for r in rows if r["workload"] in (chosen | edges)]

        profiles = list(dict.fromkeys(r["workload"] for r in rows))
        for start in range(0, len(profiles), 9):
            selected = set(profiles[start:start + 9])
            for metric, fig in accuracy_matrices(campaign, precision, [r for r in rows if r["workload"] in selected], limits):
                yield f"accuracy-{metric}", fig

    if pow_overview:
        for fig in drift_overview(campaign, groups):
            yield "block-order", fig

    if campaign["plan"]["phase"] == "confirmatory":
        comparisons = [(g, c) for g in groups for c in g["contrasts"] if c["test"]]
        for fig in sensitivity(campaign, comparisons):
            yield "paired-sensitivity", fig


def render(directories, output, workloads=(), symbols=()):
    campaigns = [load_campaign(path) for path in directories]
    require(not output.exists() or (output.is_dir() and not any(output.iterdir())), f"Choose an empty output directory: {output}")
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output.parent) as scratch:
        figures = Path(scratch) / "figures"
        figures.mkdir()
        report = figures / "benchmarks.md"
        contents = []
        sections = []
        previous_symbol = ""
        back_to_top = "[Back to top](#ccmath-benchmarks)"
        manifest = {"matplotlib": matplotlib.__version__, "numpy": np.__version__, "png_dpi": 180,
                    "sources": [c["source_hashes"] for c in campaigns], "pages": [], "markdown": None}
        with plt.rc_context({"font.family": "DejaVu Sans", "font.size": 10,
                             "text.color": INK, "axes.labelcolor": MUTED, "xtick.color": MUTED,
                             "ytick.color": INK, "axes.titlepad": 9}):
            for index, campaign in enumerate(campaigns):
                for kind, fig in pages(campaign, campaigns, workloads, symbols):
                    page = len(manifest["pages"]) + 1
                    path = figures / f"{page:03d}-{kind}.png"
                    try:
                        fig.canvas.draw()
                        fig.savefig(path, dpi=180)
                        title = fig.texts[0].get_text()
                        if kind.endswith("estimates"):
                            title = f"{fig.axes[0].get_title(loc='left')} for {title}"

                        alt = title.replace("\\", "\\\\").replace("[", "\\[").replace("]", "\\]")
                        symbol = fig.get_label()
                        if previous_symbol and previous_symbol != symbol:
                            sections.append(back_to_top)

                        if not symbol or symbol != previous_symbol:
                            anchor = f"chart-{page:03d}"
                            name = symbol or alt
                            if len(campaigns) > 1:
                                name = f"Campaign {index + 1}: {name}"

                            contents.append(f"- [{name}](#{anchor})")
                            sections.append(f'<a name="{anchor}"></a>')

                        previous_symbol = symbol
                        sections.append(f"![{alt}]({path.name})")
                        labels = [t.get_text() for t in fig.findobj(Text) if t.get_visible() and t.get_text()]
                        manifest["pages"].append({"page": page, "source": index, "png": path.name,
                                                  "sha256": digest(path), "text": labels})
                    finally:
                        plt.close(fig)

        if previous_symbol:
            sections.append(back_to_top)

        if sections:
            header = "# CCMath benchmarks"
            if any(VARIANTS["ccmath_generic"] in label for page in manifest["pages"] for label in page["text"]):
                header += ("\n\nCCMath generic is our worst-case baseline. It implements the full function in software, "
                           "though individual operations can still use hardware instructions.")

            report.write_text("\n\n".join([header, "## Index", "\n".join(contents), *sections]) + "\n", encoding="utf-8")
            manifest["markdown"] = {"file": report.name, "sha256": digest(report)}

        (figures / "manifest.json").write_text(json.dumps(manifest, indent=2, allow_nan=False) + "\n")
        figures.replace(output)


def main():
    parser = argparse.ArgumentParser(description="Render verified benchmark campaigns to Markdown with PNG figures.")
    parser.add_argument("directories", type=Path, nargs="+")
    parser.add_argument("--output", type=Path)
    parser.add_argument("--workload", action="append", default=[], help="Exact workload ID for detailed pages; repeatable")
    parser.add_argument("--symbol", action="append", default=[], help="Exact public C++ symbol for detailed pages; repeatable")
    args = parser.parse_args()
    if len(args.directories) > 1 and args.output is None:
        parser.error("--output is required for multiple campaigns")

    try:
        render(args.directories, args.output or args.directories[0] / "figures", args.workload, args.symbol)
    except (OSError, ValueError, KeyError) as error:
        parser.exit(1, f"Cannot render campaign: {error}\n")


if __name__ == "__main__":
    main()

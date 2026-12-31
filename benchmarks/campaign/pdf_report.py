import math
from dataclasses import dataclass
from itertools import groupby
from pathlib import Path
from statistics import median
from tempfile import TemporaryDirectory

from matplotlib import get_data_path
from reportlab.lib.textsplit import wordSplit
from reportlab.lib.utils import simpleSplit
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.pdfgen.canvas import Canvas

from explorer import distribution_labels
from function_labels import signature_types
from report_data import COMPARISONS, DEFAULT, FAMILIES, FEATURED, MATH_LIBRARIES, MODES, PALETTE, POINTER, PROFILES, PROVIDERS, TINTS, TYPES, WARNINGS
from suite import baseline_for
from report_data import INKS, MARKS, canonical, cpu_label, display_rows, scale_ticks, speed_change, speed_direction, standard_call, standard_label, target_label, worker_summary
from report_accuracy import distance_label


WIDTH, HEIGHT = 864, 612
LEFT, RIGHT = 38, 826
INK, MUTED, LINE = "#16273F", "#435974", "#D7E1EB"
BLUE, TEAL = "#2554B0", "#007769"
ABSENT = "–"
SHORT = {DEFAULT: "Default", POINTER: "Default via pointer", "ccmath_generic": "Generic", "ccmath_deterministic": "Deterministic",
         "ccmath_simd": "SIMD packs", "ccmath_no_simd": "RT SIMD off", "arm_libm": "Arm routines"}


@dataclass(frozen=True)
class Highlight:
    value: str
    tone: str
    mark: bool = True
    delta: str = ""
    destination: int = 0


def library_label(run, key):
    if key == "platform":
        return standard_label(run["manifest"]["standard_library"])

    return SHORT.get(key, PROVIDERS[key])


def text(pdf, x, y, value, size=9, color=INK, bold=False, *, right=False, width=None):
    font = "Bold" if bold else "Regular"
    value = str(value)

    if width:
        measured = pdfmetrics.stringWidth(value, font, size)

        if measured > width:
            size = max(6, size * width / measured)

            if pdfmetrics.stringWidth(value, font, size) > width + 0.1:
                while value and pdfmetrics.stringWidth(value + "…", font, size) > width:
                    value = value[:-1]

                value += "…"

    pdf.setFont(font, size)
    pdf.setFillColor(color)
    draw = pdf.drawRightString if right else pdf.drawString
    draw(x, HEIGHT - y, value)


def fill(pdf, x, y, w, h, color):
    pdf.setFillColor(color)
    pdf.rect(x, HEIGHT - y - h, w, h, stroke=0, fill=1)


def line(pdf, x, y, end, bottom, color=LINE, weight=0.6):
    pdf.setStrokeColor(color)
    pdf.setLineWidth(weight)
    pdf.line(x, HEIGHT - y, end, HEIGHT - bottom)


def page(pdf, title, caption, run=None, *, bookmark=True, level=None, comparisons=False, metric=None):
    number = pdf.getPageNumber()
    target = f"p{number}"
    pdf.bookmarkPage(target)

    if bookmark:
        depth = int(run is not None and title != run["name"]) if level is None else level
        pdf.addOutlineEntry(title, target, level=depth, closed=depth > 0)

    fill(pdf, LEFT, 25, 11, 11, TEAL)
    text(pdf, LEFT + 18, 34, "CCMath   /   BENCHMARKS", 9, INK, True)

    if run and title != run["name"]:
        text(pdf, RIGHT, 34, run["name"], 9, MUTED, right=True)

    if comparisons:
        metric = "Time"

    if metric:
        cue = "↑ Higher is better" if metric == "Speed" else "↓ Lower is better"
        fill(pdf, RIGHT - 178, 50, 178, 28, INK)
        text(pdf, RIGHT - 168, 68, metric, 11, "#C4F4EC", True)
        text(pdf, RIGHT - 10, 68, cue, 11.5, "#FFFFFF", True, right=True)

    text(pdf, LEFT, 73, title, 23, INK, True, width=RIGHT - LEFT - (192 if metric else 0))
    text(pdf, LEFT, 94, caption, 9, MUTED, width=RIGHT - LEFT - (346 if comparisons else 0))

    if comparisons:
        for x, direction in ((RIGHT - 338, "faster"), (RIGHT - 284, "slower")):
            fill(pdf, x, 83, 50, 15, TINTS[direction])
            text(pdf, x + 5, 94, MARKS[direction] + " " + direction, 8.4, INKS[direction], True)

        text(pdf, RIGHT, 94, "vs CCMath. Color when the 95% CI excludes 0%.", 8.6, MUTED, right=True, width=228)

    line(pdf, LEFT, 565, RIGHT, 565)

    if number > 1:
        text(pdf, LEFT, 585, "Contents", 8, BLUE, True)
        pdf.linkRect("", "p1", (LEFT, 22, LEFT + 56, 39), relative=0, thickness=0)

    if run:
        meta = run["manifest"]
        revision = meta["commit"][:12] + (" + local changes" if meta["dirty"] else "")
        text(pdf, LEFT + 65, 585, "Function index", 8, BLUE, True)
        pdf.linkRect("", run["index"], (LEFT + 65, 22, LEFT + 143, 39), relative=0, thickness=0)
        text(pdf, LEFT + 165, 585, f"{revision}   /   {meta['started'][:10]}   /   {cpu_label(meta['host'])}", 8, MUTED, width=523)

    text(pdf, RIGHT, 585, f"{number:02} / {pdf.total}", 9, INK, True, right=True)


def fmt(x):
    if x is None:
        return ABSENT

    if x == 0:
        return "0"

    if x < 0.01 or x >= 100000:
        return f"{x:.2g}".replace("e+0", "e").replace("e+", "e").replace("e-0", "e-")

    return f"{x:.3f}" if x < 1 else f"{x:.2f}" if x < 100 else f"{x:.1f}" if x < 1000 else f"{x:.0f}"


def ulps(x):
    if x is None:
        return ABSENT

    value = distance_label(x)

    return Highlight(value, "warning") if x > 1 else value


def mismatches(count):
    return Highlight(f"{count:,}", "warning") if count else "0"


def link(pdf, x, y, label, target, width, size=9):
    text(pdf, x, y, label, size, BLUE, True, width=width)
    pdf.linkRect("", target, (x, HEIGHT - y - 4, x + width, HEIGHT - y + 12), relative=0, thickness=0)


def cover(pdf, runs):
    meta = runs[0]["manifest"]
    revision = meta["commit"][:12] + (" + local changes" if meta["dirty"] else "")
    page(pdf, "Runtime and numerical accuracy", f"{meta['started'][:10]} UTC   /   Revision {revision}   /   Suite v{meta['version']}")

    for index, (label, count) in enumerate((("Configurations", len(runs)), ("Timed cases", sum(r["rows"] for r in runs)),
                                            ("Paired blocks per case", ", ".join(sorted({str(r["manifest"]["configuration"]["blocks"]) for r in runs}))))):
        x = LEFT + index * 266
        fill(pdf, x, 116, 256, 62, "#EEF4FA")
        text(pdf, x + 14, 144, f"{count:,}" if isinstance(count, int) else count, 20, BLUE, True)
        text(pdf, x + 14, 164, label, 9, MUTED)

    for offset, label in ((0, "Platform and compiler"), (275, "CPU"), (519, "Runtime")):
        text(pdf, LEFT + offset, 207, label, 10, INK, True)

    for index, run in enumerate(runs):
        y = 236 + index * 28
        meta = run["manifest"]
        link(pdf, LEFT, y, run["name"], f"build{index}", 264, 10)
        text(pdf, LEFT + 275, y, cpu_label(meta["host"]), 9, INK, width=235)
        text(pdf, LEFT + 519, y, meta["runtime_library"], 9, MUTED, width=167)
        link(pdf, RIGHT - 81, y, "Function index", f"index{index}", 81)
        line(pdf, LEFT, y + 9, RIGHT, y + 9)

    y = 262 + 28 * len(runs)
    charts = {key: number for run in reversed(runs) for key, number in run.get("library_pages", {}).items()}

    if charts:
        text(pdf, LEFT, y - 23, "Math libraries", 9, INK, True)
        x = LEFT + 87

        for key in MATH_LIBRARIES:
            if key not in charts:
                continue

            bar(pdf, key, x, y - 31, 10, 9)
            width = pdfmetrics.stringWidth(PROVIDERS[key], "Bold", 8.6) + 1
            link(pdf, x + 14, y - 23, PROVIDERS[key], f"p{charts[key]}", width, 8.6)
            x += 27 + width

    text(pdf, LEFT, y, "Reading the tables", 14, INK, True)

    for index, statement in enumerate((
            "Batch time measures independent calls. Latency includes the dependent load between calls.",
            "Direct calls use CCMath default as the baseline. Native libraries use CCMath via the same function pointer loop.",
            "Speed change measures results per second. +25% means 1.25× as fast. −50% means half as fast.",
            "Green and orange mark paired 95% intervals above and below 0%. Unshaded differences are inconclusive.",
            "Pink marks errors over 1 ULP or disagreements in the MPFR sample. A dash means no measurement.")):
        text(pdf, LEFT, y + 20 + index * 14, statement, 9.4, MUTED, width=782)

    if len(runs) == 1:
        text(pdf, LEFT, 422, "Sections", 13, INK, True)
        sections = runs[0].get("sections", {})
        spacing = min(27, 78 / max(1, (len(sections) - 1) // 4))

        for index, (title, number) in enumerate(sections.items()):
            x = LEFT + 198 * (index % 4)
            y = 446 + spacing * (index // 4)
            link(pdf, x, y, f"{title}    {number}", f"p{number}", 175, 10)

    link(pdf, LEFT, 551, "Methods and limits", "p2", 120, 10)

    if len(runs) > 1 and any(r["history"][-1]["series"] for r in runs):
        link(pdf, LEFT + 152, 551, "Compare platforms", "p3", 126, 10)

    pdf.showPage()


def methods(pdf):
    page(pdf, "Methods and limits", "For each workload and precision, every library receives the same inputs in the same order.")
    entries = [
        ("Call paths", "CCMath and the C++ standard library use direct calls in separate executables with identical optimization flags. Both can inline.",
         "For native libraries, the same loop calls either the library or the default CCMath function through a pointer. No overhead is subtracted."),
        ("Timing", "Google Benchmark warms and calibrates each case, then times preloaded batches. Output stores remain observable.",
         "An opaque zero mask keeps the next load dependent on the previous result without changing the input order."),
        ("Paired statistics", "Each block pairs baseline time with library time. We take the median of their log ratios and convert back to a percentage.",
         "We shuffle workloads and balance call order. Brackets show 95% bootstrap intervals from resampling whole blocks."),
        ("Accuracy", "References use the target format or matching MPFR bounds, rounded to nearest with ties to even. ULP counts representable steps.",
         "For multiple outputs, p99 and maximum report the worst channel. Disagreement counts include all channels."),
        ("Generated code", "The C++ calls tables pair each expression with its linked targets and selected instructions.",
         "Static disassembly includes fallback paths. It cannot tell how often a call ran."),
        ("Hardware", "Pinning a thread does not reserve a core or control clock speed and temperature.",
         "Compare counters only on the same machine."),
        ("Reproduction", "Run archives contain seeds, corpus hashes, kernel sources, build commands, disassembly, raw timings and output checks.",
         "History compares matching CPUs, operating systems, compilers, runtimes, flags, settings and input sets."),
    ]

    for index, (title, first, second) in enumerate(entries):
        y = 127 + index * 61
        text(pdf, LEFT, y, title, 10.8, BLUE, True)
        text(pdf, LEFT, y + 17, first, 9, width=783)
        text(pdf, LEFT, y + 31, second, 9, width=783)

    pdf.showPage()


def bar(pdf, key, x, top, width, height):
    color, _, pattern = PALETTE[key]
    fill(pdf, x, top, width, height, color)

    if pattern == "solid" or width < 1 or height < 1:
        return

    pdf.saveState()
    clip = pdf.beginPath()
    clip.rect(x, HEIGHT - top - height, width, height)
    pdf.clipPath(clip, stroke=0, fill=0)
    pdf.setFillColor("white")

    for i in range(2, int(width) + 6, 5):
        if pattern in ("vertical", "grid"):
            line(pdf, x + i, top, x + i, top + height, "white", 0.8)

        if pattern == "dot":
            for j in range(2, int(height) + 6, 5):
                pdf.circle(x + i, HEIGHT - top - j, 0.9, stroke=0, fill=1)

    if pattern in ("horizontal", "grid"):
        for j in range(2, int(height) + 6, 5):
            line(pdf, x, top + j, x + width, top + j, "white", 0.8)

    if pattern in ("up", "down", "cross"):
        for i in range(-math.ceil(height), math.ceil(width), 6):
            if pattern in ("up", "cross"):
                line(pdf, x + i, top + height, x + i + height, top, "white", 0.8)

            if pattern in ("down", "cross"):
                line(pdf, x + i, top, x + i + height, top + height, "white", 0.8)

    pdf.restoreState()


def function_index(pdf, run, families):
    pdf.bookmarkPage(run["index"])
    page(pdf, "Function index", "", run)
    sections = [(f"{section}  {number}", f"p{number}") for section, number in run["sections"].items()]
    columns = len(sections) if len(sections) <= 7 else math.ceil(len(sections) / 2)
    widths = [max(pdfmetrics.stringWidth(label, "Bold", 1) for label, _ in sections[i::columns]) for i in range(columns)]
    size = min(9, (RIGHT - LEFT - 8 * columns) / sum(widths))
    gap = (RIGHT - LEFT - size * sum(widths)) / columns

    for i, (label, target) in enumerate(sections):
        if i % columns == 0:
            position = LEFT

        width = size * widths[i % columns]
        link(pdf, position, 119 + i // columns * 17, label, target, width + 1, size)
        position += width + gap

    y = 140 if len(sections) <= columns else 157

    for family, names in families.items():
        if not names:
            continue

        line(pdf, LEFT, y - 4, RIGHT, y - 4)
        link(pdf, LEFT, y + 10, FAMILIES[family], f"p{run['family_pages'].get(family, 1)}", 167, 9.4)

        for i, name in enumerate(names):
            x = LEFT + 180 + i % 4 * 154
            baseline = y + 10 + i // 4 * 17
            destination = run["pages"].get(name, 1)
            text(pdf, x, baseline, name.replace("_", " "), 9.2, BLUE, True, width=107)
            text(pdf, x + 130, baseline, destination, 8.5, MUTED, right=True)
            pdf.linkRect("", f"p{destination}", (x, HEIGHT - baseline - 4, x + 132, HEIGHT - baseline + 10), relative=0, thickness=0)

        y += math.ceil(len(names) / 4) * 17 + 9

    pdf.showPage()


def row_lines(row):
    lines = 1

    for cell in row:
        if isinstance(cell, list):
            lines = max(lines, len(cell))
        elif isinstance(cell, tuple):
            lines = max(lines, row_lines(cell))
        elif isinstance(cell, Highlight) and cell.delta:
            lines = max(lines, 2)

    return lines


def chunks(rows, limit, group, *, split_overloads=False):
    sections = [(None, [row]) for row in rows] if not group else [(key, list(items)) for key, items in groupby(rows, group)]
    current = []
    used = 0

    for key, items in sections:
        lines = sum(map(row_lines, items))

        if lines > limit and split_overloads:
            if current:
                yield current
                current = []
                used = 0

            yield from chunks(items, limit, None)
            continue

        if lines > limit:
            raise ValueError(f"Table group {key} is larger than a page")

        if used + lines > limit:
            yield current
            current = []
            used = 0

        current.extend(items)
        used += lines

    if current:
        yield current


def number_cell(pdf, x, y, width, height, cell):
    color = INK
    bold = False

    if isinstance(cell, Highlight):
        color = INKS.get(cell.tone, MUTED)
        bold = bool(cell.tone) and cell.mark

        if bold:
            fill(pdf, x + 1, y - 2.8 - height / 2 + 1, width - 2, height - 2, TINTS[cell.tone])

        if cell.delta:
            text(pdf, x + width - 4, y - 5.2, cell.value, 8.4, INK, right=True, width=width - 8)
            text(pdf, x + width - 4, y + 5.2, cell.delta, 8, color, bold, right=True, width=width - 8)

            return

        if cell.destination:
            bottom = HEIGHT - y + 2.8 - height / 2
            pdf.linkRect("", f"p{cell.destination}", (x, bottom, x + width, bottom + height), relative=0, thickness=0)

        cell = cell.value

    text(pdf, x + width - 4, y, cell, 8.4, color, bold, right=True, width=width - 8)


def wrap_cell(cell, width):
    lines = []

    for part in simpleSplit(cell, "Regular", 8.4, width):
        if pdfmetrics.stringWidth(part, "Regular", 8.4) <= width:
            lines.append(part)
        else:
            lines.extend(segment for _, segment in wordSplit(part, width, "Regular", 8.4))

    return lines


def table(pdf, run, title, caption, headers, widths, rows, *, labels=1, note="", limit=27, group=None, level=None,
          library=None, index=False, related=None, destinations=None, comparisons=False, wrap=(), metric=None):
    scale = (RIGHT - LEFT) / sum(widths)

    if wrap:
        rows = [[wrap_cell(cell, widths[j] * scale - 9) if j in wrap else cell
                 for j, cell in enumerate(row)] for row in rows]

    paired = {i for row in rows for i, cell in enumerate(row) if isinstance(cell, tuple)}
    sections = list(chunks(rows, 32 if paired else limit, group, split_overloads=bool(wrap)))

    for number, chunk in enumerate(sections):
        heading = title + (f"    {number + 1}/{len(sections)}" if len(sections) > 1 else "")
        page(pdf, heading, caption, run, bookmark=number == 0, level=level, comparisons=comparisons, metric=metric)

        if related:
            runtime = run["manifest"]["runtime_library"]
            link(pdf, LEFT + 170, 34, f"{runtime}   /   C++ calls    {related}", f"p{related}", 292)

        lines = sum(map(row_lines, chunk))
        top = 145 if paired else 134
        line_height = min(13.5 if lines > len(chunk) else 24, (540 - top) / lines)
        fill(pdf, LEFT, 111, RIGHT - LEFT, top - 112, INK)
        previous = None

        for i, cells in enumerate([headers, *chunk]):
            if i == 0:
                y = 131 if paired else 125
            else:
                height = line_height * row_lines(cells)

                if i % 2 == 1:
                    fill(pdf, LEFT, top, RIGHT - LEFT, height, "#F0F5FA")

                if group and previous != group(cells):
                    line(pdf, LEFT, top, RIGHT, top, "#91A9C1", 0.9)
                    previous = group(cells)

                if destinations is not None:
                    destinations.setdefault(cells[0], pdf.getPageNumber())

                y = top + height / 2 + 2.8
                top += height

            x = LEFT

            for j, (cell, weight) in enumerate(zip(cells, widths, strict=True)):
                width = weight * scale
                right = j >= labels
                emphasis = j == 0 or cell in (DEFAULT, POINTER)
                color = "white" if i == 0 else BLUE if emphasis else INK
                inset = 5

                if i and j == library:
                    bar(pdf, cell, x + 4, y - 7, 9, 9)
                    cell = library_label(run, cell)
                    inset = 16

                if i > 1 and j == 0 and group and cell == chunk[i - 2][0] and group(cells) == group(chunk[i - 2]):
                    cell = ""

                if not i and j in paired:
                    line(pdf, x, 111, x, 144, MUTED)
                    text(pdf, x + 5, 123, cell, 8.6, "white", True, width=width - 9)
                    text(pdf, x + width / 2 - 4, 139, "Batch", 7.7, "#D7E8FF", True, right=True)
                    text(pdf, x + width - 4, 139, "Latency", 7.7, "#D7E8FF", True, right=True)
                elif index and i and j == 0 and cell:
                    target = run["pages"].setdefault(cell, pdf.getPageNumber())
                    text(pdf, x + inset, y, cell, 8.4, BLUE, True, width=width - inset - 29)
                    text(pdf, x + width - 5, y, target, 8, MUTED, right=True)

                    if target != pdf.getPageNumber():
                        pdf.linkRect("", f"p{target}", (x, HEIGHT - top, x + width, HEIGHT - top + height), relative=0, thickness=0)
                elif isinstance(cell, list):
                    for k, part in enumerate(cell):
                        text(pdf, x + inset, y + (k - (len(cell) - 1) / 2) * 11, part, 8.4, color, width=width - inset - 4)
                elif j in paired:
                    line(pdf, x, top - height, x, top)
                    half = width / 2
                    number_cell(pdf, x, y, half, height, cell[0])
                    number_cell(pdf, x + half, y, half, height, cell[1])
                elif isinstance(cell, Highlight):
                    number_cell(pdf, x, y, width, height, cell)
                else:
                    text(pdf, x + (width - 5 if right else inset), y, cell, 8.4 if i else 8.1, color,
                         bold=i == 0 or emphasis, right=right, width=width - inset - 4)

                x += width

        footer = note(chunk) if callable(note) else note

        if footer:
            text(pdf, LEFT, 554, footer, 8, MUTED, width=RIGHT - LEFT)

        pdf.showPage()


def machine(pdf, run, index):
    meta = run["manifest"]
    config, host = meta["configuration"], meta["host"]
    pdf.bookmarkPage(f"build{index}")
    page(pdf, run["name"], f"{cpu_label(host)}   /   {meta['runtime_library']}   /   {meta['runner']}", run)
    cpu = host["selected_cpu"]
    controls = f"CPU {cpu}" if cpu is not None else "No affinity lock"
    controls += f", core reservation {host['core_reservation']}, governor {host['frequency_governor'] or 'unreported'}"
    system = f"{host['system']} {host.get('os_version') or host['kernel']}, {host['machine']}, {host['logical_cpus']} logical CPUs"

    if "workers" in meta:
        workers = [worker_summary(worker) for worker in meta["workers"]]
        pinned = sum(worker["core"] is not None for worker in workers)
        busy = sum(worker["quiet"] is False for worker in workers)
        controls = f"{pinned} of {len(workers)} pinned. Physical core reservation unverified."

        if busy:
            controls += f" {busy} above 5% load at start."

        system = f"{host['system']} {', '.join(sorted({w['os'] for w in workers}))}, {host['machine']}"

    counters = ", ".join(config["counters"]) or "Unavailable"
    ld = meta["long_double"]["mant_dig"]
    precision = "same precision as double" if ld == 53 else "extended precision"
    timing = run["timing"]
    duration = f"{config['blocks']} blocks, {config['warmup'] * 1000:g} ms warmup and {config['seconds'] * 1000:g} ms minimum per block"

    if timing.get("rejected_blocks"):
        duration += f". Reran {timing['rejected_blocks']} interrupted paired block{'s' if timing['rejected_blocks'] != 1 else ''} across this build."

    gaps = (f"Wall time exceeded CPU time by over 10% in {timing['over_10_percent']:,} of {timing['observations']:,} samples. "
            f"Largest gap {fmt(1000 * timing['max_gap_seconds'])} ms.")

    if "cpu_step_ms" in timing:
        gaps += f" CPU totals in {timing['cpu_step_ms']:g} ms steps can exaggerate gaps."

    rows = [
        ("Build flags", " ".join(meta["flags"])),
        ("Time per case", duration),
        ("Estimation", f"{config['resamples']:,} paired bootstrap draws, seed {config['seed']}"),
        ("Wall vs CPU time", gaps),
        ("CPU controls", controls),
        ("Operating system", system),
        ("Long double", f"{ld} significand bits, {precision}"),
        ("Tools", f"{meta.get('standard_library', PROVIDERS['platform'])}, Google Benchmark {meta['google_benchmark']}, {run['reference'].get('version', 'MPFR unavailable')}"),
        ("Counters", counters),
        ("Corpus SHA-256", meta["corpus_sha256"]),
    ]

    for i, (label, value) in enumerate(rows):
        y = 129 + i * 20
        text(pdf, LEFT, y, label, 9, MUTED, True)
        text(pdf, LEFT + 140, y, value, 9.3, width=645)

    line(pdf, LEFT, 327, RIGHT, 327)
    text(pdf, LEFT, 352, "Linked executables", 13, INK, True)
    text(pdf, LEFT, 371, "Sizes include the harness and any libraries built into the default executable.", 9, MUTED)

    for i, (key, build) in enumerate(run["binaries"].items()):
        y = 395 + i * 20
        label = library_label(run, key) if key == "platform" else PROVIDERS[key]
        text(pdf, LEFT, y, label, 9.5, BLUE, True)
        text(pdf, 345, y, f"{build['binary_bytes']:,} bytes", right=True)
        text(pdf, 532, y, f"{build['text_bytes']:,} code bytes" if build["text_bytes"] else "Code size unavailable", right=True)
        text(pdf, RIGHT, y, f"SHA-256   {build['binary_sha256'][:20]}", 8.5, MUTED, right=True)

    controls = [f"{TYPES[typ]}  {fmt(providers[DEFAULT]['latency']['ns'][0])} ns"
                for (typ, _, _), providers in run["groups"].items() if providers[DEFAULT]["throughput"]["family"] == "control"]

    if controls:
        text(pdf, LEFT, 519, "Identity chain (not subtracted)     " + "     /     ".join(controls), 9, MUTED)

    text(pdf, LEFT, 540, f"{run['rows']:,} timed cases", 9, MUTED)

    if "workers" in meta:
        link(pdf, RIGHT - 170, 540, "Runner assignments", f"p{pdf.getPageNumber() + 1}", 170)

    pdf.showPage()


def runner_table(pdf, run):
    meta = run["manifest"]

    if "workers" not in meta:
        return

    run["sections"]["Runners"] = pdf.getPageNumber()
    rows = []

    for worker in map(worker_summary, meta["workers"]):
        number = worker["number"]
        functions = sorted(symbol.removeprefix("ccm::") for symbol, shard in meta["placement"].items() if shard == number)
        settings = [worker["cpu"], ", ".join(v for v in (worker["priority"], worker["power"]) if v)]
        load = f"{worker['load']:.1f}%" if worker["load"] is not None else "–"

        if worker["quiet"] is False:
            load += " !"

        timing = worker["timing"]
        delayed = timing["over_10_percent"] / timing["observations"]
        rows.append([str(number), ", ".join(functions), [line for line in settings if line],
                     str(worker["core"]) if worker["core"] is not None else "–", load, f"{delayed:.1%}", f"{worker['cases']:,}"])

    note = "CPU is the pinned logical processor. ! marks load above 5%. Wall gap counts samples with elapsed time over 110% of CPU time."

    if "cpu_step_ms" in run["timing"]:
        note += " A coarse CPU timer can inflate this count."

    table(pdf, run, "Runner assignments", "Each function stays on one runner for every library, input and repetition.",
          ["Runner", "Functions", "Processor and settings", "CPU", "Start load", "Wall gap", "Cases"],
          [48, 294, 216, 40, 64, 65, 55], rows, labels=3, wrap=(1,), note=note)


def vertical_scale(pdf, left, right, bottom, height, highest):
    ticks = scale_ticks(highest)
    labels = [f"{tick:g}" for tick in ticks]
    axis = left + max(22, 5 + max(pdfmetrics.stringWidth(label, "Regular", 7.5) for label in labels))

    for i, label in enumerate(labels):
        y = bottom - height * i / (len(labels) - 1)
        text(pdf, axis - 4, y + 2.5, label, 7.5, MUTED, right=True)
        line(pdf, axis - 2, y, right, y, LINE if i else MUTED)

    line(pdf, axis, bottom - height, axis, bottom, LINE)

    return axis, ticks[-1]


def chart_panels(rows):
    available = {key for providers in rows.values() for key in providers}
    builds = [key for key in COMPARISONS if key in available]
    libraries = [key for key in MATH_LIBRARIES if key in available]
    yield "Direct calls" if libraries else "", builds
    width = 6 if len(libraries) <= 6 else math.ceil(len(libraries) / 2)

    for offset in range(0, len(libraries), width):
        yield "Math libraries" if not offset else "More libraries", [POINTER, *libraries[offset:offset + width]]


def paired_chart(pdf, run):
    grouped = {typ: {} for typ in ("f64", "f32", "ld")}

    for typ, name, profile, providers in display_rows(run):
        if name in FEATURED and profile == "ordinary" and typ in grouped:
            grouped[typ][name] = providers

    panels = []

    for typ, rows in grouped.items():
        if not rows or (typ == "ld" and run["manifest"]["long_double"]["mant_dig"] == 53):
            continue

        for title, providers in chart_panels(rows):
            panels.append((TYPES[typ] + ("   /   " + title if title else ""), rows, providers))

    charts = run["library_pages"] = {}

    for mode, label in zip(MODES, ("Batch throughput", "Dependency-chain latency")):
        first = pdf.getPageNumber()

        for index, (panel, rows, providers) in enumerate(panels):
            for key in providers:
                if key in MATH_LIBRARIES:
                    charts.setdefault(key, first + index)

            run["sections"][mode.title()] = first
            page(pdf, f"{label}   /   {panel}", "Common inputs. Whiskers show 95% intervals.", run, comparisons=True)
            chart_grid(pdf, run, rows, providers, mode)

            for i, (name, _, _) in enumerate(panels):
                width = (RIGHT - LEFT) / len(panels)
                x = LEFT + width * i
                short = name.replace("Direct calls", "API").replace("Math libraries", "libm").replace("More libraries", "libm 2")

                if index == i:
                    text(pdf, x, 552, short, 8.4, INK, True, width=width - 6)
                else:
                    link(pdf, x, 552, f"{short}  {first + i}", f"p{first + i}", width - 6, 8.4)

            pdf.showPage()


def chart_grid(pdf, run, rows, providers, mode):
    names = [name for name in FEATURED if name in rows and any(key in rows[name] for key in providers[1:] or providers)]
    standard = standard_label(run["manifest"].get("standard_library"))
    columns = math.ceil(len(providers) / 2) if len(providers) > 4 else len(providers)

    for i, key in enumerate(providers):
        spacing = (RIGHT - LEFT) / columns
        x, y = LEFT + spacing * (i % columns), 109 + 18 * (i // columns)
        bar(pdf, key, x, y, 21, 11)
        text(pdf, x + 29, y + 9, standard if key == "platform" else PROVIDERS[key], 9.3, INK, True, width=spacing - 33)

    cols = min(6, len(names))
    slot = (RIGHT - LEFT + 12) / cols

    for i, name in enumerate(names):
        highest = max(max(rows[name][key][mode]["ns"]) for key in providers if key in rows[name])
        left = LEFT + (i % cols) * slot
        right = left + slot - 12
        bottom = 249 + (i // cols) * 109
        text(pdf, left, bottom - 87, name, 10, INK, True)
        text(pdf, right, bottom - 87, "ns/call", 8, MUTED, right=True)
        axis, ceiling = vertical_scale(pdf, left, right, bottom, 73, highest)
        center = (axis + right) / 2
        step = min(20, (right - axis - 4) / len(providers))
        pdf.linkRect("", f"p{run['pages'].get(name, 1)}", (left, HEIGHT - bottom, right, HEIGHT - bottom + 98),
                     relative=0, thickness=0)

        for j, key in enumerate(providers):
            if key not in rows[name]:
                continue

            value, low, high = (x * 73 / ceiling for x in rows[name][key][mode]["ns"])
            x = center + (j - len(providers) / 2) * step
            bar(pdf, key, x, bottom - value, step - 2, value)
            mid = x + (step - 2) / 2
            line(pdf, mid, bottom - low, mid, bottom - high, INK, 0.9)

            for limit in (low, high):
                line(pdf, mid - 1.8, bottom - limit, mid + 1.8, bottom - limit, INK, 0.8)

    gap = (RIGHT - LEFT - 110) / len(names)
    fill(pdf, LEFT, 368, RIGHT - LEFT, 17, "#EEF4FA")
    text(pdf, LEFT + 3, 380, "ns/call and speed", 8.2, MUTED, True)

    for i, name in enumerate(names):
        text(pdf, LEFT + 106 + gap * (i + 1), 380, name, 8.2, MUTED, True, right=True)

    warnings = False
    row_height = min(27, 132 / max(1, len(providers) - 1))

    for j, key in enumerate(providers):
        y = 397 if j == 0 else 405 + (j - .5) * row_height
        bar(pdf, key, LEFT, y - 8, 9, 9)
        text(pdf, LEFT + 14, y, library_label(run, key), 8.4, bold=True, width=94)

        for i, name in enumerate(names):
            benchmark = rows[name].get(key, {}).get(mode)
            x = LEFT + 110 + gap * i
            alert = benchmark and benchmark["accuracy"] and benchmark["accuracy"]["class"] in WARNINGS
            inset = 9 if alert else 0
            number_cell(pdf, x + inset, y, gap - inset, row_height, reading(benchmark))

            if alert:
                warnings = True
                text(pdf, x + 3, y, "!", 10, INKS["warning"], True)

        edge = 402 if j == 0 else y - 2.8 + row_height / 2
        line(pdf, LEFT, edge, RIGHT, edge)

    if warnings:
        text(pdf, LEFT + 293, 94, "!  Over 1 ULP or a disagreement", 8.3, INKS["warning"], True, width=143)


def ratio_ticks(intervals):
    low = min(1, *(triple[1] for triple in intervals))
    high = max(1, *(triple[2] for triple in intervals))
    extent = max(1 / low, high)

    for step in (1.1, 1.25, 1.5, 2):
        if extent <= step:
            return (1 / step, 1, step)

    left = -math.log2(low)
    right = math.log2(high)
    before = 2 if left >= 2 * right else 1
    after = 2 if right >= 2 * left else 1
    power = math.ceil(max(left / before, right / after))

    return tuple(2.0 ** (i * power) for i in range(-before, after + 1))


def ratio_position(value, ticks, left, right):
    return left + (right - left) * math.log(value / ticks[0]) / math.log(ticks[-1] / ticks[0])


def interval_axis(pdf, left, right, bottom, ticks):
    for value in ticks:
        x = ratio_position(value, ticks, left, right)
        label = (f"1/{1 / value:g}" if value < 0.25 else f"{value:.3g}") + "×"
        width = pdfmetrics.stringWidth(label, "Regular", 7.3)
        text(pdf, x - width / 2, 150, label, 7.3, INK if value == 1 else MUTED)
        line(pdf, x, 156, x, bottom, MUTED if value == 1 else LINE, 0.85 if value == 1 else 0.5)


def interval_mark(pdf, left, right, y, ticks, key, measurement, field):
    speed = measurement[field]
    middle, low, high = (ratio_position(x, ticks, left, right) for x in speed)
    color = PALETTE[key][0]
    line(pdf, low, y, high, y, color, 1.25)

    for x in (low, high):
        line(pdf, x, y - 2, x, y + 2, color, 0.8)

    pdf.setFillColor(color)
    pdf.setStrokeColor(color)
    pdf.setLineWidth(1.25)
    pdf.circle(middle, HEIGHT - y, 2.5, stroke=1, fill=1)
    direction = speed_direction(speed)

    if direction:
        fill(pdf, right + 8, y - 5.7, 47, 11.4, TINTS[direction])

    text(pdf, right + 52, y + 2.8, speed_change(speed[0]), 8, INKS.get(direction, MUTED),
         bool(direction), right=True, width=42)
    quality = measurement["accuracy"]

    if quality and quality["class"] in WARNINGS:
        text(pdf, left - 12, y + 3, "!", 10, INKS["warning"], True)

        return True

    return False


def interval_note(pdf, warnings):
    text(pdf, LEFT, 553, "Log scale with paired 95% intervals. 1× means no change.", 8.2, MUTED)

    if warnings:
        text(pdf, RIGHT, 553, "!  Over 1 ULP or a disagreement in the tested sample", 8.3, INKS["warning"], True, right=True)


def error_counts(rows, key, mode):
    counts = [0] * 5
    pairs = 0

    for providers in rows:
        if mode not in providers.get(key, {}):
            continue

        measurement = providers[key][mode]
        sample = measurement["accuracy"]
        reference = providers[baseline_for(key)][mode]["accuracy"]

        if not sample or not reference:
            continue

        pairs += 1

        if speed_direction(measurement["speedup"]) != "faster":
            continue

        peak, base = sample["max_ulp"], reference["max_ulp"]

        if "disagreement" in (sample["class"], reference["class"]):
            counts[3] += 1
        elif peak is None or base is None:
            counts[4] += 1
        elif peak < base:
            counts[0] += 1
        elif peak == base:
            counts[1] += 1
        else:
            counts[2] += 1

    return pairs, counts


def speed_accuracy(pdf, run, rows):
    samples = [values for typ, _, profile, values in rows if profile == "ordinary"
               and (typ != "ld" or run["manifest"]["long_double"]["mant_dig"] > 53)]

    for mode, title in zip(MODES, ("Batch throughput", "Dependency-chain latency")):
        entries = [(key, *error_counts(samples, key, mode)) for key in PROVIDERS if key != baseline_for(key)]

        if not any(pairs for _, pairs, _ in entries):
            continue

        categories = [("Lower", "#1757A1"), ("Equal", "#899BAE"), ("Higher", "#B74E09"), ("Mismatch", "#A01659")]

        if any(counts[4] for _, _, counts in entries):
            categories.append(("No finite", "#64508A"))

        run["sections"].setdefault("Speed and accuracy", pdf.getPageNumber())
        page(pdf, "Peak error when faster   /   " + title,
             "Common inputs. Each function and precision counts once. Faster requires a paired 95% interval above 0%.", run, metric="Error")
        left, right = LEFT + 238, LEFT + 460
        fill(pdf, LEFT, 112, RIGHT - LEFT, 26, INK)
        text(pdf, LEFT + 5, 129, "Implementation", 9, "#FFFFFF", True)
        text(pdf, left - 14, 129, "Faster / pairs", 8.8, "#FFFFFF", True, right=True)
        text(pdf, left, 129, "Share of faster cases by maximum ULP error", 8.7, "#FFFFFF", True, width=right - left)
        column = (RIGHT - right) / len(categories)

        for i, (label, color) in enumerate(categories):
            edge = right + column * (i + 1) - 6
            fill(pdf, edge - pdfmetrics.stringWidth(label, "Bold", 8) - 12, 122, 8, 8, color)
            text(pdf, edge, 129, label, 8, "#FFFFFF", True, right=True)

        for step in range(5):
            x = left + step * (right - left) / 4
            text(pdf, x - 6, 152, f"{25 * step}%", 7.6, MUTED)

        top = 156

        for reference in (DEFAULT, POINTER):
            panel = [(key, pairs, counts) for key, pairs, counts in entries if pairs and baseline_for(key) == reference]

            if not panel:
                continue

            fill(pdf, LEFT, top, RIGHT - LEFT, 19, "#E7EFF6")
            text(pdf, LEFT + 5, top + 13, "Compared with " + PROVIDERS[reference], 8.5, INK, True)
            top += 19

            for key, pairs, counts in panel:
                wins = sum(counts)
                bar(pdf, key, LEFT + 5, top + 6, 11, 11)
                label = library_label(run, key) if key == "platform" else PROVIDERS[key]
                text(pdf, LEFT + 22, top + 15, label, 8.5, INK, True, width=137)
                text(pdf, left - 14, top + 15, f"{wins} / {pairs}", 9, right=True)
                x = left

                for i, (_, color) in enumerate(categories):
                    count = counts[i]

                    if count:
                        width = count * (right - left) / wins
                        fill(pdf, x, top + 6, width, 11, color)
                        x += width

                    text(pdf, right + column * (i + 1) - 6, top + 15, count, 9, color if count and i in (2, 3) else INK,
                         bool(count and i in (2, 3)), right=True)

                for step in range(5):
                    tick = left + step * (right - left) / 4
                    line(pdf, tick, top, tick, top + 23, LINE, 0.5)

                top += 23
                line(pdf, LEFT, top, RIGHT, top)

        text(pdf, LEFT, 551, "Mismatch means either implementation differed from MPFR on a non-finite result, zero sign or output representation.", 8.4, MUTED)
        pdf.showPage()


def interval_grid(pdf, run, rows, providers, mode):
    intervals = [values[key][mode]["input_change"] for _, _, values in rows for key in providers
                 if mode in values.get(key, {})]
    ticks = ratio_ticks(intervals)
    applications = rows[0][1] != ""
    start = LEFT + (146 if applications else 78)
    slot = (RIGHT - start) / len(providers)
    stride = min(26, 379 / len(rows))
    bottom = 156 + stride * len(rows)
    fill(pdf, LEFT, 109, RIGHT - LEFT, 25, "#EEF4FA")
    text(pdf, LEFT + 4, 125, "Application" if applications else "Function", 9, INK, True)

    for i, (name, typ, values) in enumerate(rows):
        top = 156 + stride * i
        y = top + stride / 2

        if i % 2 == 0:
            fill(pdf, LEFT, top, RIGHT - LEFT, stride, "#F4F7FB")

        if not i or name != rows[i - 1][0]:
            link(pdf, LEFT + 4, y + 3, name.replace("_", " "),
                 f"p{run['pages'].get(name, 1)}", start - LEFT - (57 if applications else 8), 8.7)

            if applications:
                line(pdf, LEFT, top, RIGHT, top, "#A6BAD1")

        if applications:
            text(pdf, start - 6, y + 3, TYPES[typ], 7.7, MUTED, right=True)

    warnings = False

    for j, key in enumerate(providers):
        x = start + j * slot
        left, right = x + 16, x + slot - 61
        line(pdf, x, 109, x, bottom)
        bar(pdf, key, x + 7, 116, 15, 10)
        label = library_label(run, key) if key == "platform" else PROVIDERS[key]
        text(pdf, x + 27, 125, label, 9, INK, True, width=slot - 32)
        interval_axis(pdf, left, right, bottom, ticks)
        text(pdf, right + 52, 150, "Speed", 7.7, MUTED, True, right=True)

        for i, (_, _, values) in enumerate(rows):
            center = 156 + stride * (i + 0.5)

            if key not in values:
                text(pdf, x + slot / 2, center + 3, ABSENT, 8, MUTED)
                continue

            warnings |= interval_mark(pdf, left, right, center, ticks, key, values[key][mode], "input_change")

    line(pdf, LEFT, bottom, RIGHT, bottom)
    interval_note(pdf, warnings)


def packed_throughput(pdf, run, rows):
    samples = []
    simd = run["manifest"].get("simd")

    for typ, name, profile, values in rows:
        if "ccmath_simd" not in values:
            continue

        measure = values["ccmath_simd"]["throughput"]
        accuracy = measure["accuracy"]
        quality = accuracy["class"] if accuracy else ABSENT

        if quality in WARNINGS:
            quality = Highlight(quality, "warning")

        profiles = distribution_labels(name)

        if name == "squared_distance":
            profiles.update(ordinary="Independent", structured="Correlated")

        code = ", ".join(measure["instructions"]) or ABSENT
        samples.append([name.replace("_", " "), TYPES[typ], profiles[profile], simd[typ] if simd else ABSENT,
                        fmt(values[DEFAULT]["throughput"]["ns"][0]), fmt(values["platform"]["throughput"]["ns"][0]),
                        fmt(measure["ns"][0]), comparison(measure["speedup"]), quality, code])

    if not samples:
        return

    run["sections"]["SIMD packs"] = pdf.getPageNumber()
    title = "SIMD packs" + ("   /   " + simd["backend"] if simd else "")
    table(pdf, run, title, "Throughput in ns per result. The compiler can vectorize both direct loops.",
          ["Operation", "Type", "Input set", "Lanes", "Default", library_label(run, "platform"), "Packed",
           "Pack speed [95% CI]", "MPFR sample", "Pack instructions"],
          [98, 38, 82, 35, 45, 86, 42, 132, 72, 149], samples, labels=3, comparisons=True, group=lambda row: row[0],
          note="Each packed operation consumes a full vector of independent inputs. Application results count one point pair.")


def simd_switch(pdf, run, rows):
    functions = {}

    for typ, name, profile, providers in rows:
        disabled = providers.get("ccmath_no_simd")

        if not disabled or profile != "ordinary" or "latency" not in disabled:
            continue

        family = disabled["throughput"]["family"]
        functions.setdefault((family, name), {})[typ] = disabled

    groups = [(family, name, by_type) for (family, name), by_type in functions.items()]
    groups.sort(key=lambda row: (list(FAMILIES).index(row[0]), row[1]))
    panels = list(chunks(groups, 20, lambda row: row[0]))
    columns = [(typ, mode) for typ in ("f32", "f64") for mode in MODES]

    for index, panel in enumerate(panels):
        run["sections"].setdefault("Runtime SIMD", pdf.getPageNumber())
        title = "Runtime SIMD off" + (f"    {index + 1}/{len(panels)}" if len(panels) > 1 else "")
        page(pdf, title, "Positive means faster than default on common inputs. Both builds allow compiler vectorization.",
             run, metric="Speed")
        ticks = ratio_ticks([m["speedup"] for _, _, types in panel for modes in types.values() for m in modes.values()])
        fill(pdf, LEFT, 109, RIGHT - LEFT, 25, "#EEF4FA")
        text(pdf, LEFT + 5, 125, "Function", 9, INK, True)
        start = LEFT + 94
        slot = (RIGHT - start) / 4
        height = min(27, 379 / len(panel))
        bottom = 156 + height * len(panel)

        for i, (family, name, _) in enumerate(panel):
            y = 156 + height * i

            if i % 2 == 0:
                fill(pdf, LEFT, y, RIGHT - LEFT, height, "#F4F7FB")

            if i and panel[i - 1][0] != family:
                line(pdf, LEFT, y, RIGHT, y, "#A6BAD1")

            link(pdf, LEFT + 5, y + height / 2 + 3, name, f"p{run['pages'].get(name, 1)}", 84, 8.8)

        warnings = False

        for j, (typ, mode) in enumerate(columns):
            x = start + j * slot
            left, right = x + 16, x + slot - 61
            line(pdf, x, 109, x, bottom)
            label = "Batch" if mode == "throughput" else "Latency"
            text(pdf, x + 12, 125, f"{TYPES[typ]}   /   {label}", 9, INK, True)
            interval_axis(pdf, left, right, bottom, ticks)
            text(pdf, right + 52, 150, "Speed", 7.7, MUTED, True, right=True)

            for i, (_, _, types) in enumerate(panel):
                center = 156 + height * (i + .5)

                if typ in types:
                    warnings |= interval_mark(pdf, left, right, center, ticks, "ccmath_no_simd", types[typ][mode], "speedup")
                else:
                    text(pdf, x + slot / 2, center + 3, ABSENT, 8, MUTED)

        line(pdf, LEFT, bottom, RIGHT, bottom)
        interval_note(pdf, warnings)
        pdf.showPage()


def interval_pages(pdf, run):
    rows = list(display_rows(run))
    packed_throughput(pdf, run, rows)
    simd_switch(pdf, run, rows)
    speed_accuracy(pdf, run, rows)

    for profile, section, caption in (
            ("shuffled", "Input order", "Each library on the same double inputs, shuffled vs grouped."),
            ("hard", "Difficult inputs", "Each library on difficult vs common double inputs."),
            ("structured", "Applications", "Each implementation on correlated vs independent inputs.")):
        apps = profile == "structured"
        samples = [(name, typ if apps else "", values) for typ, name, sample, values in rows
                   if sample == profile and (apps or typ == "f64")]
        samples.sort(key=lambda row: (row[0], row[1]))
        available = {key for _, _, providers in samples for key in providers}
        direct = [key for key in COMPARISONS if key in available]
        peers = [key for key in PROVIDERS if key in available and key not in direct and key not in ("ccmath_simd", "ccmath_no_simd")]
        panels = [direct] if direct else []
        panels.extend(peers[i:i + 4] for i in range(0, len(peers), 4))

        for mode in (("throughput",) if apps else MODES):
            label = "Batch throughput" if mode == "throughput" else "Dependency-chain latency"

            for i, keys in enumerate(panels):
                selected = [row for row in samples if any(mode in row[2].get(key, {}) for key in keys)]

                if not selected:
                    continue

                run["sections"].setdefault(section, pdf.getPageNumber())
                suffix = f"     {i + 1}/{len(panels)}" if len(panels) > 1 else ""
                page(pdf, f"{section}   /   {label}{suffix}", caption, run, metric="Speed")
                interval_grid(pdf, run, selected, keys, mode)
                pdf.showPage()


def libraries(pdf, run):
    sources = run["libraries"]

    if not sources:
        return

    run["sections"]["Libraries"] = pdf.getPageNumber()

    for key in sources:
        if key in MATH_LIBRARIES:
            run["library_pages"].setdefault(key, pdf.getPageNumber())

    rows = [[PROVIDERS[key], sources[key]["version"] or ABSENT, sources[key]["symbols"],
             (sources[key]["sha256"] or ABSENT)[:24]] for key in PROVIDERS if key in sources]
    c_compiler = run["c_compiler"]
    table(pdf, run, "Comparison libraries", "Versions and distinct entry points used by this build.",
          ["Library", "Version or revision", "Symbols", "Binary SHA-256 prefix"], [206, 215, 88, 230], rows, labels=2,
          note=(f"Source builds use {c_compiler}. " if c_compiler else "") +
          "Full hashes and symbol names are in build.json and registration.json.")


def input_sets(pdf, run):
    labels = {
        "ordinary": ("Common", "Uniform draws from each argument domain"),
        "holdout": ("Second draw", "New seed, same domains and batch sizes"),
        "hard": ("Difficult", "Function-specific stress inputs"),
        "transition": ("Boundaries", "Thresholds and adjacent values"),
        "stratified": ("Exponent range", "Strata span first to last normal exponent"),
        "classes": ("Floating-point classes", "Zeros, subnormals, normals, infinities and NaNs"),
        "edge_heavy": ("Edge-heavy", "90% adversarial and 10% common"),
        "repeated": ("Repeated", "One tuple per workload"),
        "grouped": ("Grouped", "Three input groups in 50/25/25 proportions"),
        "shuffled": ("Shuffled", "A permutation of the grouped tuples"),
        "rare": ("Rare paths", "2% from alternate input groups"),
        "application": ("Applications", "Independent arguments"),
        "structured": ("Applications", "Correlated synthetic sequences"),
        "other": ("Specialized", "Function-specific double distributions"),
    }
    totals = {}

    for entry in run["inputs"].values():
        profile = entry["profile"]

        if profile == "ordinary" and entry["case"].startswith("app_"):
            profile = "application"

        operands = entry["operands"]
        bucket = totals.setdefault(profile if profile in labels else "other", [0] * 5)
        bucket[0] += 1
        bucket[1] += entry["count"]
        bucket[2] += entry["distinct"]
        bucket[3] += operands.get("subnormal", 0)
        bucket[4] += operands.get("infinite", 0) + operands.get("nan", 0)

    rows = [[*label, *(f"{n:,}" for n in totals[key])] for key, label in labels.items() if key in totals]
    rows.append(["Total", "", *(f"{sum(column):,}" for column in zip(*totals.values()))])
    run["sections"]["Input sets"] = pdf.getPageNumber()
    table(pdf, run, "Input sets", "Each workload counts once across libraries and timing modes. Distinct tuples are counted within each workload.",
          ["Input set", "Selection", "Workloads", "Tuples", "Distinct", "Subnormal", "Non-finite"],
          [117, 240, 71, 78, 78, 77, 67], rows, labels=2,
          note="The last two columns count individual operands. The archive records each seed and hashes both ordered and sorted tuples.")


def draw_counts(run, key, mode):
    faster = slower = opposite = uncertain = 0

    for (precision, case, profile), providers in run["groups"].items():
        if profile != "holdout" or mode not in providers.get(key, {}):
            continue

        common = run["groups"][precision, case, "ordinary"][key][mode]
        first = speed_direction(common["speedup"])
        second = speed_direction(providers[key][mode]["speedup"])

        if not first or not second:
            uncertain += 1
        elif first != second:
            opposite += 1
        elif first == "faster":
            faster += 1
        else:
            slower += 1

    return faster, slower, opposite, uncertain


def second_draw(pdf, run):
    rows = []

    for key in PROVIDERS:
        if key in (DEFAULT, POINTER):
            continue

        for mode, label in zip(MODES, ("Batch", "Latency")):
            counts = draw_counts(run, key, mode)

            if sum(counts):
                baseline = "Pointer" if baseline_for(key) == POINTER else "API"
                rows.append([key, baseline, label, sum(counts), *counts])

    if rows:
        run["sections"]["Second draw"] = pdf.getPageNumber()

    table(pdf, run, "Agreement across input draws",
          "Two independent draws from the same domains. Counts compare each library with its CCMath baseline, once per function and type.",
          ["Library", "Baseline", "Measure", "Pairs", "Faster twice", "Slower twice", "Opposite signs", "Inconclusive"],
          [136, 70, 69, 58, 99, 99, 100, 99], rows, labels=3, group=lambda row: row[0], library=0, limit=30,
          note="A pair is inconclusive if either 95% interval includes 0% at displayed precision. The intervals describe timing variation within each fixed draw.")


def accuracy_summary(pdf, run):
    rows = []

    for key in PROVIDERS:
        samples = [providers[key]["throughput"]["accuracy"] for providers in run["groups"].values()
                   if key in providers and providers[key]["throughput"]["accuracy"]]

        if not samples:
            continue

        counts = [sum(s["class"] == category for s in samples)
                  for category in ("exact", "within 1 ULP", "over 1 ULP", "disagreement", "no finite pairs")]
        maximum = max((s["max_ulp"] for s in samples if s["max_ulp"] is not None), default=None)
        nonfinite = sum(s["nonfinite_class_mismatches"] for s in samples)
        signs = sum(s["signed_zero_mismatches"] for s in samples)
        exact, adjacent, larger, disagree, nonfinite_only = counts
        rows.append([key, len(samples), exact, adjacent, mismatches(larger), mismatches(disagree), nonfinite_only,
                     ulps(maximum), mismatches(nonfinite), mismatches(signs)])

    if rows:
        run["sections"]["Accuracy"] = pdf.getPageNumber()

    table(pdf, run, "Sampled accuracy",
          "One batch sample per typed workload, including aliases. The last two columns count individual output differences.",
          ["Library", "Samples", "Exact", "1 ULP", ">1 ULP", "Disagree", "No finite pairs", "Max ULP", "Non-finite", "Signed zero"],
          [138, 67, 67, 60, 60, 75, 95, 72, 77, 81], rows, library=0, metric="Error",
          note="Non-finite, noncanonical and signed-zero differences take priority over ULP error. Some functions allow either zero sign.")


def path_differences(pdf, run):
    rows = []

    for (_, case, profile), providers in sorted(run["groups"].items()):
        for key, modes in providers.items():
            batch = modes["throughput"]
            quality = batch["accuracy"]

            if not quality or not quality.get("different_outputs"):
                continue

            chain = modes["latency"]
            changed = f"{quality['different_outputs']:,} / {batch['batch_size']:,}"
            label = distribution_labels(batch["symbol"].removeprefix("ccm::"))[profile]
            rows.append([case, label, key, Highlight(changed, "warning"), fmt(batch["ns"][0]), fmt(chain["ns"][0]),
                         ulps(quality["max_ulp"]), ulps(chain["accuracy"]["max_ulp"]),
                         quality["class"], chain["accuracy"]["class"]])

    if not rows:
        return

    run["sections"]["Output differences"] = pdf.getPageNumber()
    table(pdf, run, "Batch and latency output differences",
          "The same inputs produced different bits on two runs of each loop. Each path is checked separately against the reference.",
          ["Case", "Inputs", "Library", "Changed / total", "Batch ns", "Latency ns", "Batch max", "Chain max", "Batch sample", "Chain sample"],
          [107, 83, 108, 80, 56, 60, 60, 60, 87, 87], rows, labels=3, library=2, wrap=(0, 1),
          note="Times are ns/call. Maxima are ULP errors. Check both samples before comparing speed. The archive retains both output streams.")


def comparison(speed):
    value, low, high = map(speed_change, speed)
    bounds = f"[{low}, {high}]"
    label = f"{value}  {bounds}"
    direction = speed_direction(speed)

    if len(label) > 26:
        return Highlight(value, direction, delta=bounds)

    return Highlight(label, direction) if direction else label


def reading(benchmark, *, rate=False, mark=True):
    if not benchmark:
        return ABSENT

    value = fmt(benchmark["calls_per_second"] / 1e6 if rate else benchmark["ns"][0])
    direction = speed_direction(benchmark["speedup"])

    if mark and benchmark.get("variant") not in (DEFAULT, POINTER):
        return Highlight(value, direction, delta=speed_change(benchmark["speedup"][0]))

    return Highlight(value, direction, mark) if direction else value


def performance(pdf, run, name, groups):
    rows = []
    focus = {}
    labels = {"ordinary": "", "hard": " hard", "stratified": " range", "transition": " edge", "classes": " classes"}

    for typ in ("f64", "f32", "ld"):
        for profile, suffix in labels.items():
            providers = groups.get((typ, profile), {})

            for key in PROVIDERS:
                if key not in providers or key in ("ccmath_simd", "ccmath_no_simd"):
                    continue

                batch = providers[key]["throughput"]
                latency = providers[key].get("latency")
                quality = batch["accuracy"]
                sample = TYPES[typ] + suffix

                if profile in ("hard", "transition"):
                    item = run["inputs"][batch["workload"]]

                    if "focus" in item:
                        focus[sample] = f"{suffix.strip().title()} ({item['focus']})"

                p99 = quality["p99_ulp"] if quality else None
                maximum = quality["max_ulp"] if quality else None
                category = quality["class"] if quality else ABSENT

                if quality and quality.get("different_outputs"):
                    target = run["sections"]["Output differences"]
                    category = Highlight(f"Paths p. {target}", "warning", destination=target)
                elif category in WARNINGS:
                    category = Highlight(category, "warning")

                reference = {DEFAULT: "API baseline", POINTER: "Pointer baseline"}.get(key)
                rows.append([sample, key, reading(batch, mark=False), reading(batch, rate=True, mark=False),
                             reference or comparison(batch["speedup"]),
                             reading(latency, mark=False),
                             (reference or comparison(latency["speedup"])) if latency else ABSENT,
                             ulps(p99), ulps(maximum),
                             mismatches(quality["nonfinite_class_mismatches"]) if quality else ABSENT,
                             mismatches(quality["signed_zero_mismatches"]) if quality else ABSENT, category])

    run["pages"][name] = pdf.getPageNumber()
    sampled = any(row[-1] != ABSENT for row in rows)
    headers = ["Input", "Library", "Batch", "M/s", "Batch speed [95% CI]", "Latency", "Latency speed [95% CI]"]
    widths = [80, 92, 39, 40, 122, 44, 122]

    if sampled:
        headers.extend(["p99 ULP", "Max ULP", "NF", "±0", "Batch sample"])
        widths.extend([46, 46, 28, 28, 71])
    else:
        rows = [row[:len(headers)] for row in rows]

    def input_note(chunk):
        notes = list(dict.fromkeys(focus[row[0]] for row in chunk if row[0] in focus))

        if sampled:
            notes.append("NF and ±0 count non-finite and signed-zero differences.")

        return "    /    ".join(notes)

    title = "Performance and accuracy" if sampled else "Performance"
    caption = "Batch and latency in ns/call. M/s = million calls/s. Common inputs unless marked."

    table(pdf, run, f"{name}   /   {title}", caption,
          headers, widths, rows, labels=2, library=1, level=2, group=lambda row: row[0], note=input_note, comparisons=True,
          related=run["standard_pages"].get(name))


def duration_pair(measurements):
    if not measurements:
        return ABSENT, ABSENT

    return tuple(reading(measurements.get(mode)) for mode in MODES)


def distributions(pdf, run, name, groups):
    if ("f64", "grouped") not in groups:
        return

    labels = distribution_labels(name)
    rows = []

    for typ in ("f64", "f32", "ld"):
        profiles = {profile for precision, profile in groups if precision == typ}

        for profile in [*PROFILES, *sorted(profiles - PROFILES.keys())]:
            if profile not in profiles:
                continue

            values = groups[typ, profile]
            rows.append([TYPES[typ], labels[profile], f"{values[DEFAULT]['throughput']['batch_size']:,}",
                         *(duration_pair(values.get(k)) for k in COMPARISONS)])

    table(pdf, run, f"{name}   /   Input distributions", "Median ns/call above the speed change.",
          ["Type", "Distribution", "Inputs", *(library_label(run, k) for k in COMPARISONS)],
          [75, 108, 53, 130, 130, 130, 130], rows, labels=2, level=2, comparisons=True)


def family_tables(pdf, run, family, functions):
    groups = [(name, TYPES[typ], samples[typ, "ordinary"])
              for name, samples in functions.items() for typ in ("f64", "f32", "ld") if (typ, "ordinary") in samples]

    for baseline in (DEFAULT, POINTER):
        columns = [key for key in PROVIDERS if key != baseline and baseline_for(key) == baseline
                   and any(key in providers for _, _, providers in groups)]

        for offset in range(0, len(columns), 5):
            selected = [baseline, *columns[offset:offset + 5]]
            section = "Math libraries" if baseline == POINTER else "Direct calls"
            title = FAMILIES[family] + "   /   " + section + (" (continued)" if offset else "")
            rows = [[name, typ, *(duration_pair(values.get(k)) for k in selected)] for name, typ, values in groups
                    if any(k in values for k in selected[1:])]
            table(pdf, run, title, "Common inputs. Median ns/call above the speed change.",
                  ["Function  /  Page", "Type", *(library_label(run, k) for k in selected)], [93, 70] + [80] * len(selected), rows,
                  labels=2, group=lambda row: row[0], level=2 if offset or baseline == POINTER else 1, index=True, comparisons=True)

    for name, samples in functions.items():
        performance(pdf, run, name, samples)
        distributions(pdf, run, name, samples)


def overloads(pdf, run):
    columns = [DEFAULT, "ccmath_generic", "ccmath_deterministic", "platform"]
    families = {family: [] for family in FAMILIES}

    for (_, case, profile), providers in run["groups"].items():
        row = providers[DEFAULT]["throughput"]

        if canonical(row) or row["family"] == "control" or profile not in ("ordinary", "hard"):
            continue

        arguments, returns = signature_types(row["symbol"], case, row["input_types"], row["output_types"])
        quality = row["accuracy"]
        maximum = ulps(quality["max_ulp"]) if quality else ABSENT

        if quality and quality["class"] == "disagreement":
            maximum = Highlight("disagreement", "warning")

        families[row["family"]].append([row["symbol"].removeprefix("ccm::"), ", ".join(arguments), returns[0], PROFILES[profile],
                                       *(duration_pair(providers.get(k)) for k in columns), maximum])

    for family, rows in families.items():
        if not rows:
            continue

        run["sections"].setdefault("Overloads", pdf.getPageNumber())
        headers = ["Function", "Inputs", "Returns", "Profile", *(library_label(run, k) for k in columns)]
        widths = [75, 132, 68, 52, 102, 102, 102, 102]

        if any(row[-1] != ABSENT for row in rows):
            headers.append("Default max ULP")
            widths.append(96)
        else:
            rows = [row[:-1] for row in rows]

        note = ""

        if any(row[-1] == Highlight("disagreement", "warning") for row in rows):
            note = "Disagreement indicates a non-finite, representation or signed-zero difference."

        table(pdf, run, "Overloads   /   " + FAMILIES[family], "Median ns/call above the speed change.",
              headers, widths, sorted(rows, key=lambda row: row[:4]), labels=4, group=lambda row: row[0], note=note, comparisons=True)


def applications(pdf, run):
    columns = [*COMPARISONS]

    if "ccmath_no_simd" in run["binaries"]:
        columns.append("ccmath_no_simd")

    destinations = {}

    for profile, title, note in (
            ("ordinary", "Uniform inputs", "Each argument is drawn independently. Squared distance is the arithmetic control."),
            ("structured", "Correlated inputs", "64-step sequences use rotating points, local and distant pairs, harmonic phases, fixed time steps and varying logit gaps.")):
        rows = [[name.replace("_", " "), TYPES[typ],
                 *(reading(values[k]["throughput"]) if k in values else ABSENT for k in columns)]
                for typ, name, sample, values in display_rows(run)
                if sample == profile and values[DEFAULT]["throughput"]["family"] == "application"]
        rows.sort(key=lambda row: (row[0], ("double", "float", "long double").index(row[1])))
        table(pdf, run, "Application kernels   /   " + title, "Median ns per computation with speed change below.",
              ["Algorithm", "Type", *(library_label(run, k) for k in columns)],
              [123, 81, *([100] * len(columns))], rows, labels=2, limit=36, group=lambda row: row[0], destinations=destinations,
              related=run["standard_pages"].get("applications"), comparisons=True, note=note)

    run["pages"].update({label.replace(" ", "_"): number for label, number in destinations.items()})


def call_targets(calls, imports=None):
    if calls is None:
        return ABSENT

    labels = set()

    for call in calls:
        symbol = target_label(call).partition("(")[0]

        if "OUTLINED_FUNCTION_" in symbol:
            labels.add("outlined helper")
        elif "clang_call_terminate" in symbol:
            labels.add("terminate")
        else:
            labels.add(symbol.split("::")[-1])

    parts = sorted(labels)

    if imports:
        parts.append("loads " + ", ".join(imports))

    return ", ".join(parts) or "No call site"


def emitted_code(row):
    if not row or row["targets"] is None:
        return ABSENT

    parts = [call_targets(row["targets"], row.get("imports"))] if row["targets"] or row.get("imports") else []
    instructions = row["instructions"]
    forms = {}

    for mnemonic in instructions:
        operation, _, suffix = mnemonic.partition(".")
        forms.setdefault(operation, set()).add("." + suffix if suffix else "scalar")

    shared = {frozenset(suffixes) for suffixes in forms.values()}

    if len(instructions) > 6 and len(forms) < len(instructions) and len(shared) == 1:
        parts.append(", ".join(forms) + " (" + " and ".join(sorted(shared.pop())) + ")")
    else:
        parts.extend(instructions)

    return ", ".join(parts) or "No call identified"


def paired_code(providers, mode, library):
    public = emitted_code(providers[DEFAULT].get(mode))
    standard = emitted_code(providers["platform"].get(mode))

    if public == standard:
        return "Both / " + public if public != ABSENT else ABSENT

    return f"CCMath / {public}\n{library} / {standard}"


def standard_calls(pdf, run):
    meta = run["manifest"]
    library = standard_label(meta["standard_library"]).rsplit(" ", 1)[0]
    families = {family: [] for family in FAMILIES}

    for (_, case, profile), providers in run["groups"].items():
        if "platform" not in providers or profile != "ordinary":
            continue

        batch = providers["platform"]["throughput"]
        name = batch["symbol"].removeprefix("ccm::")

        if case.startswith("hypot3"):
            name = "hypot (3D)"
        elif case in ("nanf", "nanl"):
            name = "nan"

        if batch["family"] == "application":
            inputs = f"{len(batch['input_types'])} × {TYPES[batch['precision']]}"
        else:
            arguments, _ = signature_types(batch["symbol"], case, batch["input_types"], batch["output_types"])
            inputs = ", ".join(arguments)

        expression = standard_call(batch)
        families[batch["family"]].append([name, inputs, expression, *(paired_code(providers, mode, library) for mode in MODES)])

    for family, entries in families.items():
        if not entries:
            continue

        run["sections"].setdefault("C++ calls", pdf.getPageNumber())

        if family == "application":
            run["standard_pages"]["applications"] = pdf.getPageNumber()

        table(pdf, run, "C++ calls   /   " + FAMILIES[family],
              f"{meta['standard_library']}   /   {meta['runtime_library']}   /   Static targets and selected instructions, including fallbacks.",
              ["Function", "CCMath arguments", "C++ expression", "Batch code", "Latency code"], [85, 130, 141, 216, 216], sorted(entries), labels=5,
              group=lambda row: row[0], destinations=run["standard_pages"], wrap=(3, 4))


def diagnostics(pdf, run):
    def targets(symbol):
        return call_targets(run["kernels"].get(symbol), run.get("imports", {}).get(symbol))

    rows, counters = [], []

    for typ, name, profile, values in sorted(display_rows(run)):
        if typ != "f64" or profile != "ordinary" or name not in FEATURED:
            continue

        for key in (DEFAULT, "ccmath_generic", "ccmath_deterministic", "platform"):
            symbol = f"{name}_{key}"

            if key in values:
                rows.append([name, key, targets(symbol), targets(symbol + "_latency")])

        for provider in PROVIDERS:
            for mode, benchmark in values.get(provider, {}).items():
                samples = benchmark["counters"]

                if samples:
                    counters.append([name, provider, mode, *(fmt(samples.get(k)) for k in ("cycles", "instructions", "branch_misses"))])

    if rows:
        run["sections"]["Code"] = pdf.getPageNumber()

    table(pdf, run, "Linked call sites", "Common double inputs. Shortened symbols include fallback paths.",
          ["Function", "Library", "Batch targets", "Latency targets"], [65, 94, 314, 314], rows, labels=4, library=1, group=lambda row: row[0],
          wrap=(2, 3))

    if counters:
        run["sections"]["Counters"] = pdf.getPageNumber()

    table(pdf, run, "Hardware counters", "Median counts per call on common double inputs. Compare only within this machine.",
          ["Function", "Implementation", "Mode", "Cycles", "Instructions", "Branch misses"], [90, 165, 113, 87, 107, 105], counters, labels=3,
          library=1, group=lambda row: (row[0], row[1]))


def compiler(pdf, run):
    samples = run["compile"]

    if not samples:
        return

    run["sections"]["Compilation"] = pdf.getPageNumber()
    omitted = {(record["name"], record["implementation"]) for record in samples.get("omissions", [])}
    rows = []

    for name, values in sorted(samples["measurements"].items()):
        _, kind, operation = name.split("/")
        timings = [fmt(median(s["wall_ns"] for s in values[k]) / 1e6) if k in values else "Omitted" if (name, k) in omitted else ABSENT
                   for k in ("control", "ccmath", "ccmath_generic", "gcc_builtin", "gcem")]
        rss = median(s["peak_rss_bytes"] for s in values["ccmath"]) / 1048576
        obj = median(s["object_bytes"] for s in values["ccmath"])
        rows.append([operation, kind, *timings, fmt(rss), f"{obj:,.0f}"])

    rows.sort(key=lambda row: (row[0].partition("_")[0], row[0], row[1]))
    table(pdf, run, "Compilation and constant initialization",
          f"{samples['compiler']}   /   {samples['inputs']} inputs   /   {samples['repetitions']} builds per case   /   Median wall time in ms",
          ["Workload", "Probe", "Control", "Default", "Generic", "GCC builtin", "GCEM", "RSS (MiB)", "Object (B)"],
          [140, 104, 71, 71, 71, 85, 71, 81, 85], rows, labels=2, group=lambda row: row[0].partition("_")[0], metric="Time",
          note="RSS and object size cover CCMath default. Omitted probes failed to compile.   " + " ".join(samples["flags"]))


def history(pdf, run):
    points = run["history"]

    if len(points) < 2:
        return

    run["sections"]["History"] = pdf.getPageNumber()
    page(pdf, "Default API history", "Median ns/call on common double inputs. Scales vary by function.", run, metric="Time")

    for x, color, label in ((LEFT, BLUE, "Batch time per call"), (LEFT + 148, TEAL, "Dependency-chain latency")):
        fill(pdf, x, 116, 11, 8, color)
        text(pdf, x + 17, 124, label, 9, color, True)

    for i, name in enumerate(FEATURED):
        if not all(name in p["series"] for p in points):
            continue

        left = LEFT + 268 * (i % 3)
        top = 145 + 97 * (i // 3)
        maximum = max(p["series"][name][mode][0] for p in points for mode in MODES)
        text(pdf, left, top + 8, name, 10, INK, True)
        axis, ceiling = vertical_scale(pdf, left, left + 243, top + 78, 55, maximum)

        for j, (mode, color) in enumerate(zip(MODES, (BLUE, TEAL))):
            trend = [p["series"][name][mode][0] for p in points]
            text(pdf, left + 182 + 60 * j, top + 8, fmt(trend[-1]) + " ns", 8.3, color, True, right=True)
            coords = [(axis + (left + 243 - axis) * k / (len(trend) - 1), top + 78 - 55 * v / ceiling) for k, v in enumerate(trend)]

            for a, b in zip(coords, coords[1:]):
                line(pdf, *a, *b, color, 1.5)

            for x, y in coords:
                pdf.setFillColor(color)
                pdf.circle(x, HEIGHT - y, 2, fill=1, stroke=0)

    text(pdf, LEFT, 550, f"{points[0]['date'][:10]} to {points[-1]['date'][:10]}   /   {len(points)} matching runs. Labels show the latest medians.", 9, MUTED)
    pdf.showPage()


def document(pdf, runs):
    cover(pdf, runs)
    methods(pdf)

    if len(runs) > 1:
        for mode in MODES:
            rows = [[name, run["name"], *(fmt(v) for v in run["history"][-1]["series"][name][mode])]
                    for name in FEATURED for run in runs if name in run["history"][-1]["series"]]
            table(pdf, None, f"Platform comparison   /   {mode}", "CCMath default on common double inputs. Median ns/call with 95% bootstrap intervals.",
                  ["Function", "Platform", "Median", "Lower limit", "Upper limit"], [124, 340, 95, 100, 100], rows, labels=2,
                  group=lambda row: row[0], metric="Time")

    for index, run in enumerate(runs):
        run["index"] = f"index{index}"
        run.setdefault("pages", {})
        run.setdefault("standard_pages", {})
        run.setdefault("family_pages", {})
        run.setdefault("sections", {})["Build"] = pdf.getPageNumber()
        families = {family: {} for family in FAMILIES}

        for typ, name, profile, values in display_rows(run):
            family = values[DEFAULT]["throughput"]["family"]
            families[family].setdefault(name, {})[typ, profile] = values

        families = {key: dict(sorted(entries.items())) for key, entries in families.items()}
        machine(pdf, run, index)
        runner_table(pdf, run)
        function_index(pdf, run, families)
        paired_chart(pdf, run)
        accuracy_summary(pdf, run)
        path_differences(pdf, run)
        interval_pages(pdf, run)
        input_sets(pdf, run)
        second_draw(pdf, run)
        libraries(pdf, run)
        history(pdf, run)

        for family, functions in families.items():
            run["family_pages"][family] = pdf.getPageNumber()

            if family == "application":
                applications(pdf, run)
            elif functions:
                family_tables(pdf, run, family, functions)

        overloads(pdf, run)
        standard_calls(pdf, run)
        compiler(pdf, run)
        diagnostics(pdf, run)


def render(runs, output):
    fonts = Path(get_data_path()) / "fonts/ttf"

    for name, file in (("Regular", "DejaVuSans.ttf"), ("Bold", "DejaVuSans-Bold.ttf")):
        pdfmetrics.registerFont(TTFont(name, str(fonts / file)))

    layout = Canvas(None, pagesize=(WIDTH, HEIGHT))
    layout.total = 0
    document(layout, runs)
    pages = layout.getPageNumber() - 1
    del layout

    with TemporaryDirectory(dir=output.parent) as directory:
        staged = Path(directory) / output.name
        pdf = Canvas(str(staged), pagesize=(WIDTH, HEIGHT), pageCompression=1)
        pdf.total = pages
        pdf.setTitle("CCMath benchmarks")
        pdf.setAuthor("CCMath")
        pdf.setCreator("CCMath benchmark suite")
        pdf.setSubject("Throughput, latency and sampled numerical accuracy")
        pdf.showOutline()
        document(pdf, runs)
        pdf.save()
        staged.replace(output)

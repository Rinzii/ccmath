import argparse
import json
from collections import defaultdict
from io import BytesIO
from pathlib import Path
from tempfile import TemporaryDirectory

from pypdf import PdfReader, PdfWriter
from pypdf.annotations import Link
from reportlab.lib.colors import HexColor
from reportlab.pdfgen.canvas import Canvas

import report_accuracy
import report_timing
from bencher_report import compile_registry, compile_rows, dataset, read_evidence, runtime_rows


WIDTH, HEIGHT = 960, 540
INK = HexColor("#162935")
MUTED = HexColor("#405B68")
ACCENT = HexColor("#087E72")
RULE = HexColor("#DCE5E8")
LINK_BACKGROUND = HexColor("#EAF4F3")


def text(canvas, x, y, value, size, *, color=INK, bold=False):
    canvas.setFont("Helvetica-Bold" if bold else "Helvetica", size)
    canvas.setFillColor(color)
    canvas.drawString(x, y, value)


def index_link(canvas, links, x, y, right, label, page, *, prominent=False):
    if prominent:
        canvas.setFillColor(LINK_BACKGROUND)
        canvas.roundRect(x - 6, y - 4, right - x + 12, 18, 3, stroke=0, fill=1)

    text(canvas, x, y, label, 11, color=ACCENT if prominent else INK, bold=prominent)
    canvas.setFont("Helvetica-Bold", 10)
    canvas.setFillColor(ACCENT)
    canvas.drawRightString(right, y, str(page + 1))
    links.append(((x - 6, y - 4, right + 6, y + 11), page))


def cover(sections, *, has_initialization):
    rows = max((len(section["links"]) for section, _ in sections), default=0)
    extra_height = 15 * max(0, rows - 20)
    stream = BytesIO()
    canvas = Canvas(stream, pagesize=(WIDTH, HEIGHT + extra_height))
    margin, gap = 54, 30
    text(canvas, margin, 474 + extra_height, "CCMath benchmarks", 34, bold=True)
    text(canvas, margin, 446 + extra_height, "Index | Bencher Intel v1", 13, color=MUTED)
    links = []
    index_link(canvas, links, margin + 6, 408 + extra_height, WIDTH - margin - 6, "Methodology", 1, prominent=True)

    if not sections:
        text(canvas, margin, 369, "No chartable comparisons in this selection.", 12, color=MUTED)
    else:
        width = (WIDTH - 2 * margin - gap * (len(sections) - 1)) / len(sections)
        for column, (section, start) in enumerate(sections):
            x = margin + column * (width + gap)
            right = x + width
            text(canvas, x, 368 + extra_height, section["title"], 17, bold=True)
            text(canvas, x, 349 + extra_height, section["detail"], 10, color=MUTED)
            canvas.setStrokeColor(RULE)
            canvas.line(x, 340 + extra_height, right, 340 + extra_height)

            for row, (label, offset) in enumerate(section["links"].items()):
                y = 321 + extra_height - 15 * row
                index_link(canvas, links, x + 6, y, right - 6, label, start + offset,
                           prominent=label == "Mean summary")

        if not has_initialization:
            text(canvas, margin, 24, "No constant initialization timings for this selection.", 10, color=MUTED)

    canvas.save()

    return stream, links


def methodology(notes):
    stream = BytesIO()
    canvas = Canvas(stream, pagesize=(WIDTH, HEIGHT))
    text(canvas, 60, 468, "Methodology", 31, bold=True)
    y = 409
    for heading, lines in notes:
        text(canvas, 60, y, heading, 15, bold=True)
        for line, value in enumerate(lines):
            text(canvas, 60, y - 23 - 18 * line, value, 12, color=MUTED)

        y -= 34 + 18 * len(lines)

    canvas.save()

    return stream


def assemble(manifest, output):
    sources = [(section, PdfReader(section["path"])) for section in manifest["sections"]]
    entries = []
    page = 2
    for section, reader in sources:
        entries.append((section, page))
        page += len(reader.pages)

    first_page, links = cover(entries, has_initialization=manifest["has_initialization"])
    writer = PdfWriter()
    writer.append(first_page, outline_item="Contents", import_outline=False)
    writer.append(methodology(manifest["methods"]), outline_item="Methodology", import_outline=False)
    for section, reader in sources:
        writer.append(reader, outline_item=section["title"])

    for rectangle, target in links:
        writer.add_annotation(0, Link(rect=rectangle, border=[0, 0, 0], target_page_index=target))

    writer.add_metadata({"/Title": "CCMath benchmarks", "/Subject": "Runtime, constant initialization, and MPFR accuracy"})
    writer.page_mode = "/UseOutlines"
    with output.open("wb") as stream:
        writer.write(stream)


def add_timing(sections, work, source):
    target = work / f"timing-{len(sections)}.pdf"
    functions, summary = report_timing.render(source, target, cutoff=10)
    sections.append({
        "path": target, "title": source["measurement"],
        "detail": f"{source['compiler']} | Wall time ({source['unit']})",
        "links": {"Mean summary": summary, **{name.removeprefix("ccm::"): page for name, page in functions.items()}},
    })


def runtime_section(registration, captures):
    rows = runtime_rows(captures, registration, "mean")
    metadata = {(row["precision"], row["workload"]): row for row in registration.values()}
    return dataset(captures, rows, metadata, "runtime", "mean")


def generate(directories, output):
    captures = defaultdict(list)
    registration = {}
    for directory in directories:
        bundle = read_evidence(directory)
        for item in bundle:
            captures[item["kind"]].append(item)

        if any(item["kind"] == "runtime" for item in bundle):
            for row in json.loads((directory / "registration.json").read_text())["cases"]:
                if registration.setdefault(row["name"], row) != row:
                    raise ValueError(f"Conflicting runtime registrations for {row['name']}")

    reports = [item for kind in captures.values() for item in kind]
    identities = {(item["project"], item["commit"], item["branch"]) for item in reports}
    if len(identities) != 1:
        raise ValueError("Evidence combines distinct Bencher projects, commits or branches")

    compilers = {tuple(item["compiler"].split()) for item in reports}
    if (any(len(compiler) != 2 or compiler[0] not in {"clang", "clang++-18"} for compiler in compilers)
            or len({compiler[1] for compiler in compilers}) != 1):
        raise ValueError("All Bencher evidence must use one LLVM Clang version")

    report_ids = [item["report"]["uuid"] for item in reports]
    if len(report_ids) != len(set(report_ids)):
        raise ValueError("Duplicate Bencher reports across evidence directories")

    sections = []
    methods = {}
    with TemporaryDirectory(dir=output.parent) as directory:
        work = Path(directory)
        runtime = runtime_section(registration, captures["runtime"])
        if runtime or captures["accuracy"]:
            methods["Inputs"] = [
                "We give each implementation the same 4,096 inputs per overload and input set.",
                "Common inputs sample each argument's range uniformly. Hard inputs stress cases like large angles for sin or subnormals for sqrt.",
                "We hash the overload name with SHA-256 after adding _hard for Hard. Python Random takes the first 8 bytes in little-endian order.",
                "The original abs, fdim, fma, sqrt, and trunc Common sets use seeds 2026120500 through 2026120504 in that order.",
            ]

        if runtime:
            add_timing(sections, work, runtime)
            methods["Runtime"] = [
                "We load inputs before timing. Google Benchmark uses a 10 ms warmup target and a 50 ms timing target.",
                "It shuffles nine wall-time repetitions with a separate seed from std::random_device.",
                "Bars show the mean. Whiskers show one sample standard deviation on either side.",
            ]

        if captures["compile"]:
            registered = compile_registry()
            metadata = {(row["precision"], row["workload"]): row for row in registered.values()}
            rows = compile_rows(captures["compile"], registered, "mean")
            initialization = dataset(captures["compile"], rows, metadata, "constant-init", "mean")
            if initialization:
                add_timing(sections, work, initialization)
                methods["Constant initialization"] = [
                    "We time 64 constexpr initializers with the same compiler flags. A no-math control gives the baseline.",
                    "Common literals are evenly spaced. Hard literals use fixed patterns or a Python Random seed of overload_name:index.",
                    "We do one untimed compile per case. Then we time seven more and reverse the run order each round.",
                ]

        accuracy = captures["accuracy"]
        if accuracy:
            first = accuracy[0]
            reference = first["accuracy"]["reference"]
            if any(item["accuracy"]["reference"] != reference for item in accuracy):
                raise ValueError("Inconsistent MPFR evidence")

            source = f"Bencher Intel v1 | {first['compiler']} | {' | '.join(first['cpus'])}"
            report = {"source": source, "reference": reference,
                      "cases": [case for item in accuracy for case in item["accuracy"]["cases"]]}
            target = work / f"accuracy-{len(sections)}.pdf"
            families = report_accuracy.render(report, target)
            if families:
                sections.append({"path": target, "title": "MPFR accuracy",
                                 "detail": f"{first['compiler']} | P99 and max ULP", "links": families})
                methods["Accuracy"] = [
                    "We raise MPFR precision until the lower and upper bounds round to the same value in the result type (nearest-even).",
                    "We report P99 and maximum ULP distance for finite results. We count nonfinite mismatches separately.",
                ]

        complete = work / "report.pdf"
        assemble({"sections": sections, "methods": list(methods.items()),
                  "has_initialization": "Constant initialization" in methods}, complete)
        complete.replace(output)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Generate a benchmark PDF from saved Bencher Intel v1 artifacts.")
    parser.add_argument("--evidence", type=Path, action="append", required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    if args.output.exists() or args.output.is_symlink():
        parser.error(f"Output already exists: {args.output}")
    generate(args.evidence, args.output)

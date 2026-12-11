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
from bencher_report import (
    compile_registry, compile_rows, dataset, legacy_runtime_rows, pow_study_registry, read_evidence, runtime_rows,
)


WIDTH, HEIGHT = 960, 540
INK = HexColor("#162935")
MUTED = HexColor("#405B68")
ACCENT = HexColor("#087E72")


def text(canvas, x, y, value, size, *, color=INK, bold=False):
    canvas.setFont("Helvetica-Bold" if bold else "Helvetica", size)
    canvas.setFillColor(color)
    canvas.drawString(x, y, value)


def cover(sections, *, has_results):
    stream = BytesIO()
    canvas = Canvas(stream, pagesize=(WIDTH, HEIGHT))
    text(canvas, 60, 468, "CCMath benchmarks", 34, bold=True)
    text(canvas, 60, 435, "Bencher Intel v1", 15, color=MUTED)
    if not has_results:
        text(canvas, 60, 340, "No chartable explicit-path comparisons in this selection.", 12, color=MUTED)
    links = []
    columns = 2 if len(sections) > 10 else 1
    rows = (len(sections) + columns - 1) // columns
    for row, (section, start) in enumerate(sections):
        x = 60 + 440 * (row // rows)
        y = 388 - 33 * (row % rows)
        end = x + (400 if columns == 2 else 840)
        text(canvas, x, y, section["title"], 13, bold=True)
        text(canvas, x, y - 15, section["detail"], 10, color=MUTED)
        canvas.setFont("Helvetica-Bold", 12)
        canvas.setFillColor(ACCENT)
        canvas.drawRightString(end, y, str(start + 1))
        links.append(((x - 3, y - 19, end + 4, y + 15), start))

    canvas.save()

    return stream, links


def methodology(notes):
    stream = BytesIO()
    canvas = Canvas(stream, pagesize=(WIDTH, HEIGHT))
    text(canvas, 60, 468, "Methodology", 31, bold=True)
    for row, (heading, lines) in enumerate(notes):
        y = 399 - 100 * row
        text(canvas, 60, y, heading, 15, bold=True)
        for line, value in enumerate(lines):
            text(canvas, 60, y - 24 - 18 * line, value, 13, color=MUTED)

    canvas.save()

    return stream


def assemble(manifest, output):
    sources = [(section, PdfReader(section["path"])) for section in manifest["sections"]]
    entries = []
    page = 1
    for section, reader in sources:
        entries.append((section, page))
        page += len(reader.pages)

    entries.append(({"title": "Methodology", "detail": "Inputs, repetitions, and reference rounding"}, page))
    first_page, links = cover(entries, has_results=bool(sources))
    writer = PdfWriter()
    writer.append(first_page, outline_item="Contents", import_outline=False)
    for section, reader in sources:
        writer.append(reader, outline_item=section["title"])

    writer.append(methodology(manifest["methods"]), outline_item="Methodology", import_outline=False)
    for rectangle, target in links:
        writer.add_annotation(0, Link(rect=rectangle, border=[0, 0, 0], target_page_index=target))

    writer.add_metadata({"/Title": "CCMath benchmarks", "/Subject": "Runtime, compiler cost, and MPFR accuracy"})
    writer.page_mode = "/UseOutlines"
    with output.open("wb") as stream:
        writer.write(stream)


def add_timing(sections, work, source, title=None):
    target = work / f"timing-{len(sections)}.pdf"
    report_timing.render(source, target, cutoff=10)
    sections.append({
        "path": target, "title": title or f"{source['measurement']} | {source['statistic']}",
        "detail": source["compiler"],
    })


def runtime_sections(evidence, captures):
    registration = json.loads((evidence / "registration.json").read_text())["cases"]
    standard = {row["name"]: row for row in registration}
    pow_cases = pow_study_registry(captures)
    for name, cases, title in (("standard", standard, "Runtime | mean"), ("pow", pow_cases, "Pow study | mean")):
        rows = runtime_rows(captures, cases, "mean", suite=name)
        metadata = {(row["precision"], row["workload"]): row for row in cases.values()}
        source = dataset(captures, rows, metadata, "runtime", "mean")
        if source:
            yield title, source

    rows, metadata = legacy_runtime_rows(captures)
    source = dataset(captures, rows, metadata, "runtime", "mean")
    if source:
        source.update(timingLabel="Time per result (ns)", inputLabel="Matching input counts")
        yield "Legacy runtime | mean", source


def generate(directories, output):
    sections = []
    methods = {}
    bundles = [read_evidence(evidence) for evidence in directories]
    identities = {(item["project"], item["commit"], item["branch"]) for bundle in bundles for item in bundle}
    if len(identities) != 1:
        raise ValueError("Evidence combines distinct Bencher projects, commits or branches")

    report_ids = [item["report"]["uuid"] for bundle in bundles for item in bundle]
    if len(report_ids) != len(set(report_ids)):
        raise ValueError("Duplicate Bencher reports across evidence directories")

    registered_compile = compile_registry()
    compiler_metadata = {(row["precision"], row["workload"]): row for row in registered_compile.values()}
    with TemporaryDirectory(dir=output.parent) as directory:
        work = Path(directory)
        for evidence, captures in zip(directories, bundles, strict=True):
            kinds = defaultdict(list)
            for capture in captures:
                kinds[capture["kind"]].append(capture)

            if kinds["runtime"]:
                runtime = list(runtime_sections(evidence, kinds["runtime"]))
                for title, source in runtime:
                    add_timing(sections, work, source, title)

                if runtime:
                    methods["Runtime"] = [
                        "Matching inputs. Warmup and interleaved Google Benchmark repetitions.",
                        "Ratios use the matching workload and an explicit CCMath path measured in the same batch.",
                    ]

            if kinds["compile"]:
                sources = [dataset(kinds["compile"], compile_rows(kinds["compile"], registered_compile, mode, "mean"),
                                   compiler_metadata, mode, "mean")
                           for mode in ("runtime-compile", "constant-init")]
                for source in sources:
                    if source:
                        add_timing(sections, work, source)

                if any(sources):
                    methods["Compiler cost"] = [
                        "Same source shape and flags. A no-math control isolates the library cost.",
                        "One untimed compile, then alternating timed compiles.",
                    ]

            accuracy = kinds["accuracy"]
            if accuracy:
                first = accuracy[0]
                reference = first["accuracy"]["reference"]
                if any(item["accuracy"]["reference"] != reference or item["compiler"] != first["compiler"]
                       for item in accuracy):
                    raise ValueError("Inconsistent MPFR evidence")

                source = f"Bencher Intel v1 | {first['compiler']} | {' | '.join(first['cpus'])}"
                report = {"source": source, "reference": reference,
                          "cases": [case for item in accuracy for case in item["accuracy"]["cases"]]}
                target = work / f"accuracy-{len(sections)}.pdf"
                if report_accuracy.render(report, target):
                    sections.append({"path": target, "title": "MPFR accuracy", "detail": first["compiler"]})
                    methods["Accuracy"] = [
                        "Common and hard cases use identical input bits across backends.",
                        "Directed MPFR bounds must agree after rounding to the target format.",
                    ]

        complete = work / "report.pdf"
        assemble({"sections": sections, "methods": list(methods.items())}, complete)
        complete.replace(output)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Generate one PDF from saved Bencher Intel v1 artifacts.")
    parser.add_argument("--evidence", type=Path, action="append", required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    if args.output.exists() or args.output.is_symlink():
        parser.error(f"Output already exists: {args.output}")
    generate(args.evidence, args.output)

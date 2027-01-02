from collections import defaultdict
from copy import deepcopy
import json
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from matplotlib.figure import Figure
from matplotlib.image import imread
from matplotlib.text import Text

from bencher_evidence import capture_identity, check_accuracy_cases, check_runtime_cases, validate_report
from bencher_report import markdown as report_markdown, read_evidence, registration_cases, render_sections, runtime_rows, runtime_section
from report_profiles import check_campaign
from report_timing import GENERIC, grouped_figure, library_name, plt, report_groups, summary_figure, summary_inputs, time_change


PROJECT = "ccmath"
JOB = "01a262a2-daa5-75bf-be24-2d9718f60cdc"
REPORT = "01a262a2-daa5-75bf-be24-2d997061087a"
COMMIT = "120e382d4c90bbdbe6bd3d848cb94b35972ce1fc"
BRANCH = "ian/expand-benchmarks"
CPUS = ["Intel(R) Xeon(R) Processor @ 3.20GHz (GenuineIntel)", "family 6, model 158, stepping 10", "4 vCPUs"]
CLANG = "clang 18.1.3"
GCC = "g++-13 13.3.0"


def entry(provider, elapsed):
    return {
        "benchmark": {"name": f"standard/f64/sin_ordinary/{provider}/real_time"},
        "variant": {"parameters": {}},
        "measures": [{"measure": {"slug": "latency"}, "metrics": [
            {"name": "median", "value": elapsed}, {"name": "mean", "value": elapsed + 2},
            {"name": "std_dev", "value": 1},
        ]}],
    }


def evidence(entries, testbed="intel-v1", report_id=REPORT):
    return {
        "project": PROJECT, "job": JOB, "compiler": CLANG, "repetitions": 9, "cpus": CPUS,
        "commit": COMMIT, "branch": BRANCH, "testbed": testbed, "kind": "runtime",
        "runUrl": "https://github.com/Rinzii/ccmath/actions/runs/48858433480/attempts/1",
        "expectedCases": [item["benchmark"]["name"] for item in entries],
        "report": {
            "uuid": report_id, "job": JOB, "adapter": "cpp_google", "parse_outcome": "parsed",
            "testbed": {"slug": testbed, "spec": {"slug": "intel-v1"}},
            "branch": {"name": BRANCH, "head": {"version": {"hash": COMMIT}}},
            "start_time": "2026-12-11T01:20:48Z", "results": [entries],
        },
    }


def registry(providers):
    return {entry(provider, 1)["benchmark"]["name"]: {
        "name": entry(provider, 1)["benchmark"]["name"], "precision": "f64", "workload": "sin_ordinary",
        "variant": provider, "symbol": "ccm::sin", "input_types": ["f64"], "output_types": ["f64"],
    } for provider in providers}


class BencherReportTests(unittest.TestCase):
    def test_capture_requires_a_processed_job_and_guest_cpu(self):
        log = "\n".join([
            f"Submitted Bencher job {JOB}", "Job status: Processed",
            f"Benchmark guest CPU: {CPUS[0]}", f"Benchmark guest CPU signature: {CPUS[1]}",
            "Benchmark guest CPU count: 4",
            f"View report: https://bencher.dev/console/projects/ccmath/reports/{REPORT}",
        ])
        self.assertEqual(capture_identity(log, PROJECT), (JOB, REPORT, CPUS))

        with self.assertRaisesRegex(ValueError, "Processed"):
            capture_identity(log.replace("Processed", "Pending"), PROJECT)

        with self.assertRaisesRegex(ValueError, "guest CPU count"):
            capture_identity(log.replace("Benchmark guest CPU count: 4", ""), PROJECT)

    def test_report_must_match_job_revision_and_registered_cases(self):
        capture = evidence([entry("ccmath_generic", 50)])
        report = capture["report"]
        validate_report(report, JOB, REPORT, COMMIT, BRANCH, "intel-v1", "cpp_google")
        check_runtime_cases(report, capture["expectedCases"])

        with self.assertRaisesRegex(ValueError, "report identity"):
            validate_report(report, JOB, REPORT, COMMIT, BRANCH, "localhost", "cpp_google")

        with self.assertRaisesRegex(ValueError, "registered runtime batch"):
            check_runtime_cases(report, capture["expectedCases"] * 2)

    def test_runtime_batch_matches_google_benchmark_size_parameters(self):
        benchmark = "BM_basic_abs_ccm_scalar"
        rows = []

        for size in (8, 16):
            row = entry("ccmath_generic", 50)
            row["benchmark"]["name"] = f"{benchmark}/real_time"
            row["variant"]["parameters"] = {"@arg0": size}
            rows.append(row)

        report = evidence(rows)["report"]
        report["bmf_version"] = 1
        check_runtime_cases(report, [f"{benchmark}/{size}/real_time" for size in (8, 16)])

        with self.assertRaises(ValueError):
            check_runtime_cases(report, [f"{benchmark}/{size}/real_time" for size in (8, 32)])

    def test_gcem_uses_the_explicit_reference_from_its_own_batch(self):
        providers = ("ccmath_public", "ccmath_builtin", "ccmath_generic", "glibc_libm", "gcem")
        main = evidence([entry("ccmath_public", 1), entry("ccmath_builtin", 100),
                         entry("ccmath_generic", 200), entry("glibc_libm", 120)])
        isolated = evidence([entry("gcem", 3000), entry("ccmath_generic", 150), entry("ccmath_builtin", 80)], "intel-v1-gcem")

        for statistic, expected in (("median", 150), ("mean", 152)):
            groups = runtime_rows([main, isolated], registry(providers), statistic)
            variants = groups["f64", "sin_ordinary"]
            self.assertEqual(set(variants), {"CCMath generic", "GNU libm", "GCEM"})
            self.assertEqual(variants["GCEM"]["matchedBaseline"], expected)

        del isolated["report"]["results"][0][1]
        groups = runtime_rows([main, isolated], registry(providers), "median")
        self.assertTrue(groups["f64", "sin_ordinary"]["GCEM"]["separateBatch"])

    def test_saved_timing_groups_do_not_reuse_a_builtin_ratio(self):
        group = {
            "workload": "sin_ordinary", "precision": "f64", "referenceLibrary": "CCMath compiler builtin",
            "variants": [{"library": "ccmath_builtin", "latency": 1}, {"library": "ccmath_generic", "latency": 5},
                         {"library": "glibc_libm", "latency": 10}, {"library": "gcem", "latency": 25, "matchedBaseline": 2},
                         {"library": "std::sin", "latency": 1}, {"library": "gcc_builtin", "latency": 1}],
        }
        source = {"measurement": "Runtime", "functions": [{"name": "ccm::sin", "groups": [group]}]}
        groups = list(report_groups(source))
        raw, ratios, _ = summary_inputs(groups, ["Common inputs"])
        self.assertEqual(set(raw["Common inputs"]), {"CCMath generic", "GNU libm", "GCEM"})
        self.assertEqual(ratios["Common inputs"], {"GNU libm": [2]})

        del group["variants"][1]
        self.assertEqual(list(report_groups(source)), [])

    def test_accuracy_payload_must_match_the_published_workload_counts(self):
        accuracy = {"cases": [{"sample_class": "hard", "workload": "sin_hard", "channel": "value", "count": 4096}]}
        report = {"uuid": REPORT, "results": [[{
            "benchmark": {"name": "accuracy/hard/sin_hard/value"},
            "measures": [{"measure": {"slug": "input-count"}, "metrics": [{"name": "value", "value": 4096}]}],
        }]]}
        check_accuracy_cases(report, accuracy)
        different = deepcopy(accuracy)
        different["cases"][0]["count"] = 64

        with self.assertRaisesRegex(ValueError, "workload counts"):
            check_accuracy_cases(report, different)

    def render(self, root):
        charts = []
        savefig = Figure.savefig

        def capture(figure, *args, **kwargs):
            charts.append("\n".join(label.get_text() for label in figure.findobj(Text) if label.get_visible()))
            savefig(figure, *args, **kwargs)

        reports = read_evidence(root)
        captures = defaultdict(list)

        for item in reports:
            captures[item["kind"]].append(item)

        cases, batch_size = {}, None

        if captures["runtime"]:
            registered = json.loads((root / "registration.json").read_bytes())
            cases = {row["name"]: row for row in registered["cases"]}
            batch_size = registered.get("batch_size")

        output = root / "report"
        output.mkdir()

        with patch.object(Figure, "savefig", capture):
            sections = render_sections(captures, cases, batch_size, None, output)

        markdown = report_markdown(reports, *sections)
        self.assertTrue(markdown.startswith("# CCMath benchmarks\n"))
        sections = markdown.split("\n### ")[1:]

        for section in sections:
            body = section.partition("\n## ")[0].rstrip()
            self.assertTrue(body.endswith("[Back to top](#ccmath-benchmarks)"), body)

        self.assertEqual(markdown.count("[Back to top]"), len(sections))
        images = [line.split("](", 1)[1][:-1] for line in markdown.splitlines() if line.startswith("![")]
        self.assertEqual(len(images), len(charts))
        self.assertCountEqual(images, [path.relative_to(output).as_posix() for path in output.rglob("*.png")])
        self.assertFalse(list(output.rglob("*.pdf")))

        for image in images:
            self.assertGreater(imread(output / image).size, 0)

        for text in [markdown, *charts]:
            self.assertNotIn("CCMath compiler builtin", text)
            self.assertNotIn("ccmath_builtin", text)
            self.assertNotIn("public API", text)
            self.assertNotIn("median", text.lower())

        return markdown, charts

    def test_markdown_links_to_methodology_and_runtime_charts(self):
        providers = ("ccmath_public", "ccmath_builtin", "ccmath_generic", "glibc_libm")
        capture = evidence([entry(provider, value) for provider, value in zip(providers, (1, 200, 250, 180), strict=True)])
        capture["runUrl"] = "https://github.com/Rinzii/ccmath/actions/runs/48858433480"

        with TemporaryDirectory() as directory:
            root = Path(directory)
            (root / f"report-{REPORT}.json").write_text(json.dumps(capture))
            (root / "registration.json").write_text(json.dumps({"cases": list(registry(providers).values())}))
            markdown, (summary, timing) = self.render(root)

        self.assertIn("[Runtime](#runtime)", markdown)
        self.assertIn("![Runtime means](runtime-means.png)", markdown)
        index = markdown.split("## Runtime\n")[0]
        self.assertIn(f"[GitHub Actions run]({capture['runUrl']})", index)
        self.assertIn("## Index", index)
        self.assertIn("| Function | Runtime |", index)
        self.assertIn("| sin | [Common](#runtime-for-sin) |", index)
        self.assertNotIn("#compile-time-initialization-for-sin", index)
        self.assertIn("### Runtime for sin", markdown)
        self.assertIn("(runtime/sin.png)", markdown)
        self.assertIn(f"/reports/{REPORT})", markdown)
        self.assertIn("No constant initialization timings", markdown)
        self.assertIn("[Methodology](#methodology)", markdown)
        self.assertIn("## Methodology", markdown)
        self.assertIn(f"/blob/{COMMIT}/benchmarks/src/standard/prepare_corpus.py", markdown)
        self.assertIn("Common inputs sample", markdown)
        self.assertIn("Hard inputs stress", markdown)
        self.assertIn("We use CCMath's generic implementation as the baseline", markdown)
        self.assertNotIn("worst-case", summary)
        self.assertIn("Benchmark means", summary)
        self.assertNotIn("repetitions", timing)
        self.assertNotIn("builtin", timing.lower())
        self.assertNotIn("builtin", summary.lower())
        self.assertIn("252.00\n", timing)
        self.assertIn("Batch time (ns)", timing)
        self.assertNotIn("%", timing)
        self.assertIn("Lower is better", timing)
        self.assertNotIn(CLANG, timing)
        self.assertNotIn("3.20GHz", timing)

    def test_summary_uses_only_measured_panels_and_omits_notes(self):
        providers = ("ccmath_generic", "glibc_libm")
        capture = evidence([entry(provider, elapsed) for provider, elapsed in zip(providers, (30, 20), strict=True)])
        runtime = runtime_section(registry(providers), [capture])

        for measurement, unit in (("Runtime", "ns"), ("Compile-time initialization", "ms")):
            source = dict(runtime, measurement=measurement, unit=unit, cutoff=10)
            figure = summary_figure(source, list(report_groups(source)))
            self.addCleanup(plt.close, figure)
            figure.canvas.draw()
            captions = {text.get_text(): text for text in figure.texts}
            self.assertEqual(set(captions), {"Benchmark means", "Lower is better", "Common inputs"})
            self.assertEqual(len(figure.axes), 2)
            self.assertIn("27\nn=2", [label.get_text() for label in figure.axes[0].texts])
            self.assertIn(unit, figure.axes[0].get_ylabel())
            renderer = figure.canvas.get_renderer()
            bounds = [text.get_window_extent(renderer) for text in figure.texts]
            bounds.extend(axis.get_tightbbox(renderer) for axis in figure.axes)

            for index, box in enumerate(bounds):
                self.assertTrue(figure.bbox.contains(*box.min) and figure.bbox.contains(*box.max))
                self.assertFalse(any(box.overlaps(other) for other in bounds[:index]))

    def test_four_paired_peers_have_distinct_colors_and_fit(self):
        libraries = [GENERIC, "glibc_libm", "llvm_libc", "arm_libm", "core_math"]
        variants = {library_name(name): {"library": library_name(name), "latency": i, "changeInterval": [-2, 2]}
                    for i, name in enumerate(libraries, 1)}
        workloads = [(label, GENERIC, variants) for label in ("Ordinary", "Wide range", "Large exponents", "Integer exponents")]
        source = {"measurement": "Runtime", "unit": "ns", "timingLabel": "ns / call"}
        figure = grouped_figure(source, "Generic pow", [("Common inputs", workloads)])
        self.addCleanup(plt.close, figure)
        figure.canvas.draw()
        colors = [bar.get_facecolor() for bar in figure.axes[0].patches[:5]]
        self.assertEqual(len(set(colors)), 5)
        self.assertEqual(colors, [handle.get_facecolor() for handle in figure.legends[0].legend_handles])
        self.assertEqual({text.get_text() for text in figure.legends[0].texts},
                         {GENERIC, "GNU libm", "LLVM libm", "Arm Optimized Routines", "CORE-MATH"})
        boxes = [figure.legends[0].get_window_extent(), figure.axes[0].get_tightbbox(figure.canvas.get_renderer())]
        boxes.extend(label.get_window_extent() for label in figure.texts)

        for index, box in enumerate(boxes):
            self.assertTrue(figure.bbox.contains(*box.min) and figure.bbox.contains(*box.max))
            self.assertFalse(any(box.overlaps(other) for other in boxes[:index]))

    def test_missing_generic_does_not_fall_back_to_old_builtin_measurements(self):
        providers = ("ccmath_builtin", "glibc_libm")
        capture = evidence([entry(provider, 50) for provider in providers])

        with TemporaryDirectory() as directory:
            root = Path(directory)
            (root / f"report-{REPORT}.json").write_text(json.dumps(capture))
            (root / "registration.json").write_text(json.dumps({"cases": list(registry(providers).values())}))
            markdown, charts = self.render(root)

        self.assertIn("No chartable comparisons", markdown)
        self.assertNotIn("CCMath generic", markdown)
        self.assertNotIn("## Index", markdown)
        self.assertEqual(charts, [])

    def test_runtime_ignores_dedicated_pow_and_legacy_suites(self):
        entries = []

        for provider, elapsed in (("ccmath_generic", 30), ("glibc_libm", 20), ("ccmath_public", 1)):
            row = entry(provider, elapsed)
            row["benchmark"]["name"] = f"pow/f64/wide_range/{provider}/real_time"
            entries.append(row)

        for provider, elapsed in (("gen", 62), ("openlibm", 78), ("ccm", 6)):
            row = entry(provider, elapsed)
            row["benchmark"]["name"] = f"BM_power_sqrt_{provider}_rand_double/real_time"
            row["variant"]["parameters"] = {"@arg0": 8}
            entries.append(row)

        self.assertIsNone(runtime_section({}, [evidence(entries)]))

    def test_runtime_pairs_common_and_hard_inputs_by_overload(self):
        standard = {}
        entries = []
        providers = ("ccmath_generic", "glibc_libm")

        for profile in ("ordinary", "hard"):
            for precision in ("f64", "f32"):
                for provider, row in zip(providers, registry(providers).values(), strict=True):
                    workload = f"sin_{precision}_{profile}"
                    name = f"standard/{precision}/{workload}/{provider}/real_time"
                    standard[name] = dict(row, name=name, precision=precision, workload=workload,
                                          input_types=[precision], output_types=[precision])
                    measured = entry(provider, 40)
                    measured["benchmark"]["name"] = name
                    entries.append(measured)

        groups = runtime_section(standard, [evidence(entries)])["functions"][0]["groups"]
        self.assertEqual([group["workload"] for group in groups],
                         ["sin_f32_ordinary", "sin_f32_hard", "sin_f64_ordinary", "sin_f64_hard"])

        with TemporaryDirectory() as directory:
            root = Path(directory)
            (root / f"report-{REPORT}.json").write_text(json.dumps(evidence(entries)))
            (root / "registration.json").write_text(json.dumps({"batch_size": 4, "cases": list(standard.values())}))
            markdown, (_, timing) = self.render(root)

        self.assertIn("| sin | [Common and hard](#runtime-for-sin) |", markdown)
        self.assertEqual(markdown.count("(runtime/sin.png)"), 1)
        self.assertIn("nanoseconds per call", markdown)
        self.assertEqual(timing.count("ns / call"), 2)
        self.assertEqual(timing.count("float sin(float)"), 2)
        self.assertEqual(timing.count("double sin(double)"), 2)
        self.assertLess(timing.index("Common inputs"), timing.index("Hard inputs"))
        self.assertEqual(timing.splitlines().count("10.50"), 8)
        self.assertNotIn("%", timing)

    def test_gcem_panel_uses_its_own_timed_reference(self):
        providers = ("ccmath_generic", "glibc_libm", "gcem")
        main = evidence([entry("ccmath_generic", 398), entry("glibc_libm", 198)])
        isolated = evidence([entry("ccmath_generic", 98), entry("gcem", 498)], "intel-v1-gcem",
                            "01a262b1-c376-7075-b54a-8d8c7eee6ab6")

        with TemporaryDirectory() as directory:
            root = Path(directory)

            for capture in (main, isolated):
                (root / f"report-{capture['report']['uuid']}.json").write_text(json.dumps(capture))

            (root / "registration.json").write_text(json.dumps({"batch_size": 10, "cases": list(registry(providers).values())}))
            markdown, (_, timing) = self.render(root)

        for capture in (main, isolated):
            self.assertIn(f"/reports/{capture['report']['uuid']})", markdown)

        self.assertIn("GCEM batch", timing)
        self.assertNotIn("%", timing)

        for label in ("40.00", "20.00", "10.00", "50.00"):
            self.assertIn(label, timing.splitlines())

        self.assertEqual(time_change({"latency": 4}, {"latency": 5, "separateBatch": True})[0], "-")
        self.assertEqual(time_change({"latency": 4}, None)[0], "-")

    def test_invalid_batch_sizes_and_duplicate_registrations(self):
        for size in (0, -1, None, True, 3.5):
            with self.subTest(size=size), self.assertRaisesRegex(ValueError, "batch_size"):
                registration_cases({"batch_size": size, "cases": []})

        cases = list(registry(("ccmath_generic",)).values())

        with self.assertRaisesRegex(ValueError, "Duplicate runtime registration"):
            registration_cases({"batch_size": 4096, "cases": cases * 2})

    def test_markdown_includes_compiler_and_accuracy_charts(self):
        compile_entries = []

        for mode in ("runtime", "constant-init"):
            for implementation, value in (("ccmath_generic", 60_000_000), ("ccmath_builtin", 1_000_000),
                                          ("gcc_builtin", 12_000_000), ("gcem", 50_000_000), ("control", 5_000_000)):
                row = entry(implementation, value)
                row["benchmark"]["name"] = f"compile/{mode}/sin"
                row["variant"]["parameters"] = {"compiler": GCC, "implementation": implementation, "inputs": 64}

                if implementation == "ccmath_generic":
                    row["variant"]["parameters"]["gcc_builtin_supported"] = "yes"

                compile_entries.append(row)

        compiler = evidence(compile_entries, "intel-v1-compile-gcc")
        compiler["kind"] = "compile"
        compiler["compiler"] = GCC
        compiler["repetitions"] = 7
        compiler["report"]["adapter"] = "json"

        cases = []
        entries = []

        for profile in ("hard", "ordinary"):
            for precision in ("f32", "f64"):
                workload = f"sin_{precision}_{profile}"
                cases.append({
                    "function": "ccm::sin", "operation": "sin", "family": "trig", "precision": precision,
                    "workload": workload, "sample_class": profile, "channel": "value",
                    "count": 4096, "input_types": [precision], "providers": [{"id": "ccmath_generic"}, {"id": "ccmath_builtin"}],
                    "pairs": [{"left": "mpfr", "right": "ccmath_generic", "p99_ulp": 1, "max_ulp": 4,
                               "ulp_distance_counts": {"1": 7, "2-15": 2, "16+": 0},
                               "nonfinite_class_mismatches": 0, "signed_zero_mismatches": 0}],
                })
                entries.append({
                    "benchmark": {"name": f"accuracy/{profile}/{workload}/value"},
                    "measures": [{"measure": {"slug": "input-count"}, "metrics": [{"name": "value", "value": 4096}]}],
                })

        accuracy = evidence(entries, "intel-v1-clang-accuracy", "01a262b1-c376-7075-b54a-8d8c7eee6ab6")
        accuracy["kind"] = "accuracy"
        accuracy["report"]["adapter"] = "json"
        accuracy["accuracy"] = {"reference": {"id": "mpfr", "version": "MPFR"}, "cases": cases}

        with TemporaryDirectory() as directory:
            root = Path(directory)

            for capture in (compiler, accuracy):
                (root / f"report-{capture['report']['uuid']}.json").write_text(json.dumps(capture))

            markdown, (summary, timing, heatmap) = self.render(root)

        self.assertNotIn("Runtime compile time", markdown)
        index = markdown.split("## Compile-time initialization\n")[0]
        self.assertIn("| Function | Compile-time initialization | MPFR accuracy |", index)
        self.assertIn("| sin | [Common](#compile-time-initialization-for-sin) | [Trigonometry](#trigonometry) |", index)
        self.assertIn("## Compile-time initialization", markdown)
        self.assertIn("(constant-initialization-means.png)", markdown)
        self.assertIn("(constant-initialization/sin.png)", markdown)
        self.assertNotIn("%", timing)
        self.assertIn("+55.00 ms", timing)
        self.assertIn("+45.00 ms", timing)
        self.assertIn("GCC 13.3.0", markdown)
        self.assertIn("LLVM Clang 18.1.3", markdown)
        self.assertIn("GCC builtin", timing)
        self.assertIn("GCC\nbuiltin", summary)
        self.assertIn("GCC builtin vs control", timing)
        self.assertIn("+7.00 ms", timing)
        self.assertNotIn("GCC builtin", heatmap)
        self.assertNotIn(GCC, summary)
        self.assertNotIn(GCC, timing)
        self.assertNotIn("No constant initialization timings", markdown)
        self.assertIn("## MPFR accuracy", markdown)
        self.assertIn("### Trigonometry", markdown)
        self.assertIn("[Trigonometry](#trigonometry)", markdown)
        self.assertIn("(accuracy/trigonometry-1.png)", markdown)
        self.assertIn("P99 / max ULP", heatmap)
        self.assertIn("Lower is better", heatmap)
        self.assertNotIn("nearest-even", heatmap)
        self.assertNotIn("practical target", heatmap)
        labels = [f"ccm::sin({precision})\n{profile} inputs"
                  for precision in ("float", "double") for profile in ("Common", "Hard")]
        positions = [heatmap.index(label) for label in labels]
        self.assertEqual(positions, sorted(positions))
        self.assertIn("## Methodology", markdown)

    def test_only_initialization_accepts_gcc_evidence(self):
        capture = evidence([entry("ccmath_generic", 50)])
        profiles = dict(capture, architecture="x64", platform="Linux")
        compiler = dict(capture, kind="compile", compiler=GCC, testbed="intel-v1-compile-gcc")
        check_campaign(profiles, compiler)

        for change in ({"compiler": CLANG}, {"compiler": "g++-13 12.2.0"}, {"compiler": "g++-13 13.unknown"},
                       {"compiler": "g++-13 13.3.0-beta"}, {"testbed": "intel-v1-compile-clang"}, {"kind": "runtime"},
                       {"kind": "accuracy"}, {"commit": "0" * 40}):
            with self.subTest(change=change), self.assertRaisesRegex(ValueError, "different campaign"):
                check_campaign(profiles, compiler | change)

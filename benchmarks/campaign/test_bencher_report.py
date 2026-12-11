from copy import deepcopy
import json
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from pypdf import PdfReader

from bencher_evidence import capture_identity, check_accuracy_cases, check_runtime_cases, validate_report
from bencher_report import runtime_rows
from report import generate, runtime_section


PROJECT = "ccmath"
JOB = "01a262a2-daa5-75bf-be24-2d9718f60cdc"
REPORT = "01a262a2-daa5-75bf-be24-2d997061087a"
COMMIT = "120e382d4c90bbdbe6bd3d848cb94b35972ce1fc"
BRANCH = "ian/expand-benchmarks"
CPUS = ["Intel(R) Xeon(R) Processor @ 3.20GHz (GenuineIntel)", "family 6, model 158, stepping 10", "4 vCPUs"]
CLANG = "clang 18.1.3"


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
        "commit": COMMIT, "branch": BRANCH, "testbed": testbed, "kind": "runtime", "runUrl": None,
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
        isolated = evidence([entry("gcem", 3000), entry("ccmath_builtin", 150)], "intel-v1-gcem")
        for statistic, expected in (("median", 150), ("mean", 152)):
            groups = runtime_rows([main, isolated], registry(providers), statistic)
            variants = groups["f64", "sin_ordinary"]
            self.assertNotIn("CCMath public API", variants)
            self.assertEqual(variants["GCEM"]["matchedBaseline"], expected)

        del isolated["report"]["results"][0][1]
        groups = runtime_rows([main, isolated], registry(providers), "median")
        self.assertTrue(groups["f64", "sin_ordinary"]["GCEM"]["separateBatch"])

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

    def test_unified_pdf_links_to_methodology_and_mean_summary(self):
        providers = ("ccmath_public", "ccmath_builtin", "ccmath_generic", "glibc_libm")
        capture = evidence([entry(provider, value) for provider, value in zip(providers, (1, 200, 250, 180), strict=True)])
        with TemporaryDirectory() as directory:
            root = Path(directory)
            (root / f"report-{REPORT}.json").write_text(json.dumps(capture))
            (root / "registration.json").write_text(json.dumps({"cases": list(registry(providers).values())}))
            pdf = root / "benchmarks.pdf"
            generate([root], pdf)
            reader = PdfReader(pdf)
            pages = [page.extract_text() for page in reader.pages]
            targets = [link.get_object()["/Dest"][0] for link in reader.pages[0]["/Annots"]]
            self.assertEqual(targets, [reader.pages[index].indirect_reference for index in (1, 3, 2)])

        self.assertEqual(len(pages), 4)
        self.assertIn("Runtime", pages[0])
        self.assertIn("Mean summary", pages[0])
        self.assertIn("sin", pages[0])
        self.assertIn("No constant initialization timings", pages[0])
        self.assertIn("Methodology", pages[1])
        self.assertIn("2026120500", pages[1])
        self.assertIn("Common inputs sample", pages[1])
        self.assertIn("Hard inputs stress", pages[1])
        self.assertIn("Mean of 9 repetitions", pages[2])
        self.assertIn("202\n", pages[2])
        self.assertIn("Benchmark means", pages[3])
        self.assertIn("Lower is better", pages[2])
        self.assertIn(CLANG, pages[2])
        self.assertIn("3.20GHz", pages[2])
        self.assertFalse(any("public API" in page for page in pages))
        self.assertFalse(any("median" in page.lower() for page in pages))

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

    def test_unified_pdf_includes_compiler_and_accuracy_sections(self):
        compiler_id = "clang++-18 18.1.3"
        compile_entries = []
        for mode in ("runtime", "constant-init"):
            for implementation, value in (("ccmath_generic", 60_000_000), ("gcem", 50_000_000), ("control", 5_000_000)):
                row = entry(implementation, value)
                row["benchmark"]["name"] = f"compile/{mode}/sin"
                row["variant"]["parameters"] = {"compiler": compiler_id, "implementation": implementation, "inputs": 64}
                compile_entries.append(row)

        compiler = evidence(compile_entries, "intel-v1-compile-clang")
        compiler["kind"] = "compile"
        compiler["compiler"] = compiler_id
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
                    "count": 4096, "input_types": [precision], "providers": [{"id": "ccmath_generic"}],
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
            pdf = root / "benchmarks.pdf"
            generate([root], pdf)
            reader = PdfReader(pdf)
            pages = [page.extract_text() for page in reader.pages]
            targets = [link.get_object()["/Dest"][0] for link in reader.pages[0]["/Annots"]]
            self.assertEqual(targets[-1], reader.pages[-1].indirect_reference)

        self.assertNotIn("Runtime compile time", pages[0])
        self.assertIn("Compile-time initialization", pages[0])
        self.assertIn("Mean summary", pages[0])
        self.assertIn(compiler_id, pages[0])
        self.assertNotIn("No constant initialization timings", pages[0])
        self.assertFalse(any("median" in page.lower() for page in pages))
        self.assertIn("MPFR accuracy", pages[0])
        self.assertIn("Trigonometry", pages[0])
        self.assertIn("P99 / max ULP", pages[-1])
        labels = [f"ccm::sin({precision})\n{profile} inputs"
                  for precision in ("float", "double") for profile in ("Common", "Hard")]
        positions = [pages[-1].index(label) for label in labels]
        self.assertEqual(positions, sorted(positions))
        self.assertIn("Methodology", pages[1])

    def test_report_rejects_non_clang_evidence(self):
        capture = evidence([entry("ccmath_generic", 50)])
        capture["compiler"] = "gcc 14.2.0"
        with TemporaryDirectory() as directory:
            root = Path(directory)
            (root / f"report-{REPORT}.json").write_text(json.dumps(capture))
            (root / "registration.json").write_text(json.dumps({"cases": list(registry(("ccmath_generic",)).values())}))
            with self.assertRaisesRegex(ValueError, "one LLVM Clang version"):
                generate([root], root / "benchmarks.pdf")

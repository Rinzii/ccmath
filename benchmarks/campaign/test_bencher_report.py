from copy import deepcopy
import json
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from pypdf import PdfReader

from bencher_evidence import capture_identity, check_accuracy_cases, check_runtime_cases, validate_report
from bencher_report import runtime_rows
from report import generate, runtime_sections


PROJECT = "ccmath"
JOB = "01a262a2-daa5-75bf-be24-2d9718f60cdc"
REPORT = "01a262a2-daa5-75bf-be24-2d997061087a"
COMMIT = "120e382d4c90bbdbe6bd3d848cb94b35972ce1fc"
BRANCH = "ian/expand-benchmarks"
CPUS = ["Intel(R) Xeon(R) Processor @ 3.20GHz (GenuineIntel)", "family 6, model 158, stepping 10", "4 vCPUs"]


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
        "project": PROJECT, "job": JOB, "compiler": "gcc 14.2.0", "repetitions": 9, "cpus": CPUS,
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

    def test_unified_pdf_charts_mean_timings_and_puts_methods_last(self):
        providers = ("ccmath_public", "ccmath_builtin", "ccmath_generic", "glibc_libm")
        capture = evidence([entry(provider, value) for provider, value in zip(providers, (1, 200, 250, 180), strict=True)])
        with TemporaryDirectory() as directory:
            root = Path(directory)
            (root / f"report-{REPORT}.json").write_text(json.dumps(capture))
            (root / "registration.json").write_text(json.dumps({"cases": list(registry(providers).values())}))
            pdf = root / "benchmarks.pdf"
            generate([root], pdf)
            pages = [page.extract_text() for page in PdfReader(pdf).pages]

        self.assertEqual(len(pages), 4)
        self.assertIn("Runtime | mean", pages[0])
        self.assertIn("Mean of 9 repetitions", pages[1])
        self.assertIn("202\n", pages[1])
        self.assertIn("Benchmark means", pages[2])
        self.assertIn("Lower is better", pages[1])
        self.assertIn("gcc 14.2.0", pages[1])
        self.assertIn("3.20GHz", pages[1])
        self.assertIn("Methodology", pages[-1])
        self.assertFalse(any("public API" in page for page in pages))
        self.assertFalse(any("median" in page.lower() for page in pages))

    def test_additional_runtime_sections_use_mean_and_actual_result_counts(self):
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

        with TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "registration.json").write_text(json.dumps({"cases": []}))
            sections = dict(runtime_sections(root, [evidence(entries)]))

        pow_group = sections["Pow study | mean"]["functions"][0]["groups"][0]
        self.assertEqual(pow_group["difficulty"], "Hard inputs")
        self.assertEqual([row["latency"] for row in pow_group["variants"]], [32, 22])
        legacy = sections["Legacy runtime | mean"]
        self.assertEqual(legacy["timingLabel"], "Time per result (ns)")
        self.assertEqual([row["latency"] for row in legacy["functions"][0]["groups"][0]["variants"]], [8, 10])

    def test_unified_pdf_includes_compiler_and_accuracy_sections(self):
        compile_entries = []
        for mode in ("runtime", "constant-init"):
            for implementation, value in (("ccmath_generic", 60_000_000), ("gcem", 50_000_000), ("control", 5_000_000)):
                row = entry(implementation, value)
                row["benchmark"]["name"] = f"compile/{mode}/sin"
                row["variant"]["parameters"] = {"compiler": "gcc 14.2.0", "implementation": implementation, "inputs": 64}
                compile_entries.append(row)

        compiler = evidence(compile_entries, "intel-v1-compile-gcc")
        compiler["kind"] = "compile"
        compiler["repetitions"] = 7
        compiler["report"]["adapter"] = "json"

        native = entry("ccmath_generic", 4096)
        native["benchmark"]["name"] = "accuracy/hard/sin_hard/value"
        native["measures"] = [{"measure": {"slug": "input-count"}, "metrics": [{"name": "value", "value": 4096}]}]
        accuracy = evidence([native], "intel-v1-gcc-accuracy", "01a262b1-c376-7075-b54a-8d8c7eee6ab6")
        accuracy["kind"] = "accuracy"
        accuracy["report"]["adapter"] = "json"
        accuracy["accuracy"] = {
            "reference": {"id": "mpfr", "version": "MPFR"},
            "cases": [{
                "function": "ccm::sin", "operation": "sin", "family": "trig",
                "workload": "sin_hard", "sample_class": "hard", "channel": "value",
                "count": 4096, "input_types": ["f64"], "providers": [{"id": "ccmath_generic"}],
                "pairs": [{"left": "mpfr", "right": "ccmath_generic", "p99_ulp": 1, "max_ulp": 4,
                           "ulp_distance_counts": {"1": 7, "2-15": 2, "16+": 0},
                           "nonfinite_class_mismatches": 0, "signed_zero_mismatches": 0}],
            }],
        }
        with TemporaryDirectory() as directory:
            root = Path(directory)
            for capture in (compiler, accuracy):
                (root / f"report-{capture['report']['uuid']}.json").write_text(json.dumps(capture))
            pdf = root / "benchmarks.pdf"
            generate([root], pdf)
            pages = [page.extract_text() for page in PdfReader(pdf).pages]

        self.assertIn("Runtime compile time | mean", pages[0])
        self.assertIn("Compile-time initialization | mean", pages[0])
        self.assertFalse(any("median" in page.lower() for page in pages))
        self.assertIn("MPFR accuracy", pages[0])
        self.assertIn("P99 / max ULP", pages[-2])
        self.assertIn("Methodology", pages[-1])

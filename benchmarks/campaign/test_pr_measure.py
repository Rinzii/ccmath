import json
import math
import unittest
from pathlib import Path
from subprocess import CompletedProcess
from tempfile import TemporaryDirectory
from unittest.mock import patch

from function_labels import function_label
from pr_measure import measure, regression_blocks


class PrMeasureTests(unittest.TestCase):
    def setUp(self):
        self.temp = TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.base, self.pr = self.root / "main", self.root / "pr"
        self.models = {}
        self.calls = []
        self.times = {self.base: [1, 10, 100], self.pr: [2, 11, 50]}
        self.modes = {self.base: "release", self.pr: "release"}
        self.rewrite = lambda rows: rows

        for binary in (self.base, self.pr):
            directory = self.root / (binary.name + "-corpus")
            directory.mkdir()
            self.models[binary] = {"corpus_directory": str(directory), "timing_backend": "google_benchmark",
                                   "rounding": "nearest", "ftz": False, "daz": False, "cases": [],
                                   "wire_bytes": {"f32": 4, "f64": 8}, "batch_size": 8}
            self.add_case(binary, "ccm::sin", "sin", "f64")
            self.add_case(binary, "ccm::sin", "sin_f32", "f32")
            self.add_case(binary, "ccm::cos", "cos", "f64")
            self.add_case(binary, "ccm::sin", "sin", "f64", "mpfr")

        mock_run = patch("pr_measure.subprocess.run", side_effect=self.invoke)
        mock_run.start()
        self.addCleanup(mock_run.stop)

    def add_case(self, binary, symbol, label, precision, variant="ccmath_public"):
        model = self.models[binary]
        workload = label + "_ordinary"
        path = Path(model["corpus_directory"]) / f"{precision}_{workload}.bin"
        path.write_bytes(bytes(8 * model["wire_bytes"][precision]))
        model["cases"].append({"symbol": symbol, "precision": precision, "workload": workload,
                               "name": f"standard/{precision}/{workload}/{variant}/real_time", "variant": variant,
                               "input_types": [precision], "output_types": [precision], "channels": ["value"],
                               "operation": label, "input_file": str(path)})

    def invoke(self, arguments, **options):
        binary = arguments[0]

        if arguments[1] == "--describe":
            return CompletedProcess(arguments, 0, json.dumps(self.models[binary]).encode())

        settings = dict(arg[2:].split("=", 1) for arg in arguments[1:])
        self.assertEqual(settings["benchmark_min_time"], "0.01s")
        self.assertEqual(settings["benchmark_min_warmup_time"], "0.003")
        names = Path(options["env"]["CCMATH_BENCHMARK_ORDER"]).read_text().splitlines()
        context = dict(pair.split("=") for pair in settings["benchmark_context"].split(","))
        block = int(context["block_id"])
        self.calls.append((binary, block, names))
        context.update(library_build_type=self.modes[binary], timing_backend="google_benchmark", rounding="nearest", ftz="false", daz="false")
        elapsed = self.times[binary][block - 1]
        rows = [{"name": name, "run_type": "iteration", "threads": 1, "iterations": 4, "time_unit": "ns",
                 "real_time": elapsed * 8, "cpu_time": elapsed * 8, "items_per_second": 1e9 / elapsed} for name in names]
        Path(settings["benchmark_out"]).write_text(json.dumps({"context": context, "benchmarks": self.rewrite(rows)}))

        return CompletedProcess(arguments, 0)

    def test_multiple_typed_cases_and_alternation(self):
        self.add_case(self.pr, "ccm::sin", "sin_new", "f64")
        report = measure(self.base, self.pr, {"ccm::sin", "ccm::cos"}, {"ccm::sin"})
        self.assertEqual(len(self.calls), 18)

        for block in range(1, 4):
            calls = [(side, names) for side, number, names in self.calls[:12] if number == block]
            first, second = (self.base, self.pr) if block % 2 else (self.pr, self.base)
            self.assertEqual([side for side, _ in calls], [first, second, second, first])
            shared = calls[0][1]
            self.assertEqual(len(shared), 2)
            self.assertEqual(calls[1][1], shared)
            self.assertEqual(calls[2][1], shared[::-1])
            self.assertEqual(calls[3][1], shared[::-1])

        self.assertTrue(all(all("/ccmath_public/" in n for n in names) for _, _, names in self.calls))
        self.assertTrue(all(len(names) == 1 for _, _, names in self.calls[12:]))
        self.assertIn("ccm::sin(float)", report)
        self.assertIn("ccm::sin(double)", report)
        self.assertIn("[sin_new]", report)
        self.assertIn("[sin]", report)
        self.assertIn("Main only", report)
        self.assertIn("PR only", report)
        self.assertEqual(report.count("−9.1%"), 2)

    def test_latency_and_throughput_do_not_repeat_the_workload_name(self):
        for model in self.models.values():
            row = next(case for case in model["cases"] if case["symbol"] == "ccm::cos")
            model["cases"].append(dict(row, name=row["name"].replace("standard/", "latency/"), measurement="latency"))

        report = measure(self.base, self.pr, {"ccm::cos"}, {"ccm::cos"})
        self.assertIn("ccm::cos(double) returns double throughput", report)
        self.assertIn("ccm::cos(double) returns double latency", report)
        self.assertNotIn("[cos]", report)

    def test_linear_drift_cancels_between_identical_revisions(self):
        def drift(rows):
            elapsed = 1 + len(self.calls)

            return [dict(row, real_time=elapsed * 8, cpu_time=elapsed * 8, items_per_second=1e9 / elapsed) for row in rows]

        self.rewrite = drift
        report = measure(self.base, self.pr, {"ccm::cos"}, {"ccm::cos"})
        self.assertIn("| 7.5 | 7.5 | 0% | 0% to 0% |", report)

    def test_paired_ratio_uses_block_pairs(self):
        self.times[self.pr] = [9, 1, 11]
        report = measure(self.base, self.pr, {"ccm::cos"}, {"ccm::cos"})
        self.assertIn("| 10 | 9 | +809.1% | −88.9% to +900% |", report)

    def test_library_build_modes(self):
        self.modes[self.base] = self.modes[self.pr] = "debug"
        report = measure(self.base, self.pr, {"ccm::sin"}, {"ccm::sin"})
        self.assertIn("Google Benchmark reports a debug library build.", report)

        with self.assertRaisesRegex(ValueError, "library mode"):
            measure(self.base, self.pr, {"ccm::sin"}, {"ccm::sin"}, evidence=self.root / "debug")

        self.modes[self.pr] = "release"

        with self.assertRaisesRegex(ValueError, "library mode"):
            measure(self.base, self.pr, {"ccm::sin"}, {"ccm::sin"})

    def test_advisory_requires_consistent_paired_slowdowns(self):
        for count in (1, 8, 99, 1200):
            self.assertLessEqual(count / 2 ** regression_blocks(count), 0.05)

        for binary in (self.base, self.pr):
            first = self.models[binary]["cases"][2]
            self.models[binary]["cases"].append(dict(first, measurement="latency",
                                                     name=first["name"].replace("standard/", "latency/")))

        for index, (last, alerts) in enumerate(((1, 0), (1.10, 0), (1.25, 2))):
            self.times = {self.base: [1] * 8, self.pr: [1.25] * 7 + [last]}
            evidence = self.root / str(index)
            measure(self.base, self.pr, {"ccm::cos"}, {"ccm::cos"}, evidence=evidence)
            paired = json.loads((evidence / "paired.json").read_bytes())
            self.assertEqual(len(paired["alerts"]), alerts)
            self.assertEqual(paired["blocks"], 8)
            self.assertEqual((paired["seconds"], paired["warmup"]), (0.01, 0.003))
            self.assertEqual(paired["familywise_sign_bound"], 2 / 256)
            self.assertEqual(len(list((evidence / "raw").glob("*.json"))), 32)
            reports = json.loads((evidence / "regressions.json").read_bytes())
            self.assertEqual({items[0]["parameters"]["measurement"] for items in reports.values()}, {"throughput", "latency"})

            for items in reports.values():
                self.assertEqual(items[0]["measures"]["paired-ratio"], {"value": last, "median": 1.25})

    def test_missing_revision_or_empty_scope(self):
        report = measure(None, self.pr, set(), {"ccm::sin"})
        self.assertNotIn("Speed vs base", report)
        self.assertIn("median of 3 runs", report)
        self.assertEqual(report.count("PR only"), 2)
        self.assertEqual(report.count("PR only | n/a |"), 2)
        self.assertTrue(all(side == self.pr for side, _, _ in self.calls))
        self.assertIn("No affected", measure(None, None, set(), set()))

        with self.assertRaisesRegex(ValueError, "Missing native"):
            measure(None, self.pr, {"ccm::sin"}, {"ccm::sin"})

    def test_invalid_selections_and_inputs(self):
        with self.assertRaisesRegex(ValueError, "No ordinary CCMath case"):
            measure(self.base, self.pr, {"ccm::erf"}, set())

        row = self.models[self.pr]["cases"][0]
        row["channels"] = ["other"]

        with self.assertRaisesRegex(ValueError, "Typed signature"):
            measure(self.base, self.pr, {"ccm::sin"}, {"ccm::sin"})

        row["channels"] = ["value"]
        path = Path(row["input_file"])
        path.write_bytes(bytes([1]) + bytes(path.stat().st_size - 1))

        with self.assertRaisesRegex(ValueError, "Different corpus"):
            measure(self.base, self.pr, {"ccm::sin"}, {"ccm::sin"})

        self.assertFalse(self.calls)

    def test_invalid_raw_data_never_produces_deltas(self):
        corruptions = [
            lambda rows: [], lambda rows: rows * 2,
            lambda rows: [dict(rows[0], real_time=math.nan)],
            lambda rows: [dict(rows[0], error_occurred=True)],
            lambda rows: [dict(rows[0], items_per_second=0.25)],
        ]

        for rewrite in corruptions:
            with self.subTest(rewrite=rewrite):
                self.rewrite = rewrite

                with self.assertRaises(ValueError):
                    measure(self.base, self.pr, {"ccm::cos"}, {"ccm::cos"})

    def test_selected_call_labels(self):
        self.assertEqual(function_label("ccm::nan", "nan_ordinary", ["u8"], ["f64"]), "ccm::nan(const char*) returns double")

        for qualifier, suffix in [("", "*"), ("_reference", "&")]:
            self.assertEqual(function_label("ccm::frexp", f"frexp{qualifier}_ordinary", ["f64"], ["f64", "i32"]),
                             f"ccm::frexp(double, int{suffix}) returns double")

        self.assertEqual(function_label("ccm::modff", "modff_ordinary", ["f32"], ["f32", "f32"]),
                         "ccm::modff(float, float*) returns float")


if __name__ == "__main__":
    unittest.main()

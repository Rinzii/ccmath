from hashlib import sha256
import json
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import Mock, patch
from zipfile import ZipFile

import numpy as np

import explorer
import pdf_report
import report_data
import suite


class InputComparisonTests(unittest.TestCase):
    def test_matching_blocks_implementation_and_profile(self):
        config = {"blocks": 4, "resamples": 1000, "seed": 61}
        cases, times = {}, {}

        for mode in report_data.MODES:
            for key in (suite.DEFAULT, "platform", suite.POINTER, "glibc_libm"):
                for profile in ("ordinary", "hard", "grouped", "shuffled"):
                    name = "/".join((key, profile, mode))
                    cases["f64", "sin_" + profile, mode, key] = dict(case_id="sin", profile=profile, family="trig", symbol="ccm::sin",
                                                                     precision="f64", measurement=mode, variant=key, batch_size=4, name=name)
                    times[name] = [3, 60, 4, 2]

        times["glibc_libm/grouped/latency"] = [9, 180, 12, 6]
        times["platform/hard/throughput"] = [6, 120, 8, 4]
        effects = report_data.profile_effects(cases, times, config)
        self.assertEqual(len(effects), 16)
        np.testing.assert_allclose(effects["f64", "sin_shuffled", "latency", "glibc_libm"], [3, 3, 3])
        np.testing.assert_allclose(effects["f64", "sin_hard", "throughput", "platform"], [.5, .5, .5])
        self.assertEqual(effects["f64", "sin_hard", "latency", "platform"], [1, 1, 1])
        cases["f64", "sin_grouped", "latency", "glibc_libm"]["batch_size"] += 1

        with self.assertRaisesRegex(ValueError, "Unmatched input profiles"):
            report_data.profile_effects(cases, times, config)

    def test_interval_ticks_contain_one_and_both_limits(self):
        for low, high in ((1, 1), (.99, 1.003), (.6, .81), (1.08, 1.9), (1 / 173, 4), (.01, 9000), (14, 20)):
            ticks = pdf_report.ratio_ticks([[1, low, high]])
            self.assertIn(1, ticks)
            self.assertLessEqual(ticks[0], low)
            self.assertGreaterEqual(ticks[-1], high)
            np.testing.assert_allclose([pdf_report.ratio_position(tick, ticks, 5, 185) for tick in ticks],
                                       np.linspace(5, 185, len(ticks)))

    def test_speed_intervals_keep_accuracy_alerts(self):
        sample = {"speedup": [1.2, 1.1, 1.3], "input_change": [.7, .6, .8]}

        for status in (None, "exact", "within 1 ULP", "over 1 ULP", "disagreement"):
            sample["accuracy"] = {"class": status} if status else None
            warning = status in ("over 1 ULP", "disagreement")

            for field, label in (("speedup", "+20%"), ("input_change", "−30%")):
                with patch("pdf_report.text") as draw:
                    marked = pdf_report.interval_mark(Mock(), 0, 100, 20, (.5, 1, 2), "ccmath_no_simd", sample, field)
                    self.assertEqual(marked, warning)
                    self.assertEqual([call.args[3] for call in draw.call_args_list], [label, "!"] if warning else [label])

    def test_error_tradeoffs_exclude_unpaired_and_inconclusive_results(self):
        def row(error, low=1.1, status="within 1 ULP"):
            return {"throughput": {"accuracy": {"max_ulp": error, "class": status}, "speedup": [1.2, low, 1.3]}}

        pairs = [{suite.DEFAULT: row(0), suite.POINTER: row(1), "musl": candidate}
                 for candidate in (row(0), row(1), row(50), row(0, status="disagreement"), row(None, status="no finite pairs"),
                                   row(1, 1), {"throughput": {"accuracy": None}})]
        self.assertEqual(pdf_report.error_counts(pairs, "musl", "throughput"), (6, [1, 1, 1, 1, 1]))
        self.assertEqual(pdf_report.error_counts(pairs, "musl", "latency"), (0, [0] * 5))


class ExplorerTests(unittest.TestCase):
    def test_accuracy_follows_the_measured_loop(self):
        batch = {"class": "over 1 ULP", "p99_ulp": 8192, "max_ulp": 8192, "different_outputs": 3}
        chain = dict(batch, **{"class": "exact", "p99_ulp": 0, "max_ulp": 0})
        row = {"blocks": {}, "ns": [1, 1, 1], "speedup": [1, 1, 1], "counters": {}}
        record = explorer.measurements({"throughput": dict(row, accuracy=batch), "latency": dict(row, accuracy=chain)})
        self.assertEqual(record["accuracy"]["max_ulp"], "8192")
        self.assertEqual(record["latencyAccuracy"]["max_ulp"], "0")
        self.assertEqual(record["latencyAccuracy"]["different_outputs"], 3)

    def test_archive_keeps_precision_pairing_and_reproduction_metadata(self):
        config = {"blocks": 3, "resamples": 1000, "seed": 42}
        run = {"manifest": {"configuration": config, "started": "2026-12-20", "corpus_sha256": "a" * 64},
               "reference": {"id": "mpfr"}, "groups": {}, "inputs": {}}
        info = {"name": "Linux arm64", "series": {}, "families": {}, "samples": {}}
        view = report_data.front_page([])
        view["runs"].append(info)
        quality = {"class": "over 1 ULP", "nonfinite_class_mismatches": 0, "noncanonical_pairs": 0,
                   "signed_zero_mismatches": 0, "p99_ulp": 1, "max_ulp": 2**64 + 1}

        for name, family in (("sin", "trig"), ("exp", "expo")):
            row = {"case_id": name, "workload": name + "_ordinary", "symbol": "ccm::" + name, "precision": "f64",
                   "family": family, "input_types": ["f64"], "output_types": ["f64"], "counters": {"cycles": 21},
                   "ns": [4, 3, 5], "speedup": [1, 1, 1], "accuracy": quality, "targets": [name + "@plt"], "instructions": ["fadd"],
                   "blocks": {"wall": [5, 3, 4], "cpu": [4.5, 3, 4], "iterations": [50, 70, 55], "position": [2, 1, 3]}}
            run["inputs"][row["workload"]] = {"seed": 2**63 + 5, "count": 4096}
            run["groups"]["f64", name, "ordinary"] = {
                suite.DEFAULT: {"throughput": row, "latency": dict(row, input_change=[1, .8, 1.1])},
                "core_math": {"throughput": dict(row, source_symbol="cr_" + name, accuracy=None)},
            }

        with TemporaryDirectory() as folder:
            target, duplicate = [Path(folder) / filename for filename in ("observations.zip", "repeat.zip")]

            for path in (target, duplicate):
                explorer.write_observations(path, [run], view)

            self.assertEqual(target.read_bytes(), duplicate.read_bytes())

            with ZipFile(target) as files:
                self.assertCountEqual(files.namelist(), ["index.json", "0/draws.json", "0/trig.json", "0/expo.json"])
                index = json.loads(files.read("index.json"))
                self.assertEqual(index["summarySha256"], sha256(json.dumps(view, separators=(",", ":")).encode()).hexdigest())
                self.assertEqual(index["runs"][0]["cases"][0]["signature"], "(double) returns double")
                np.testing.assert_array_equal(json.loads(files.read("0/draws.json")), suite.bootstrap_draws(3, 1000, 42))
                case = json.loads(files.read("0/trig.json"))["sin"]
                self.assertEqual(case["calls"]["core_math"]["throughput"]["source_symbol"], "cr_sin")
                self.assertEqual(case["calls"][suite.DEFAULT]["throughput"]["targets"], ["sin@plt"])
                profile = case["profiles"]["ordinary"]
                self.assertEqual(profile["seed"], str(2**63 + 5))
                self.assertNotIn("accuracy", profile["providers"]["core_math"])
                public = profile["providers"][suite.DEFAULT]
                self.assertEqual(public["accuracy"]["max_ulp"], str(2**64 + 1))
                self.assertEqual(public["throughput"]["wall"], [5, 3, 4])
                self.assertEqual(public["throughput"]["speedup"], [1, 1, 1])
                self.assertEqual(public["throughput"]["position"], [2, 1, 3])
                self.assertEqual(public["latency"]["inputChange"], [1, .8, 1.1])


if __name__ == "__main__":
    unittest.main()

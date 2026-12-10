import csv
import json
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from study import SUITE_TARGETS, block_plan, build


class StudyBuild(unittest.TestCase):
    def test_configures_only_the_selected_benchmark_suites(self):
        for suites, function in ((("pow",), None), (("standard",), "ccm::sqrt"), (("pow", "standard"), None)):
            with self.subTest(suites=suites), patch("study.run") as run:
                build("clang++", Path("build"), suites, ["-DCCM_BENCH_ALL=ON", "-DCCM_BENCHMARK_FUNCTION=ccm::sin"], True, function)
                configure, compile_targets = run.call_args_list
                options = dict(arg[2:].split("=", 1) for arg in configure.args if str(arg).startswith("-DCCM_BENCH_"))
                self.assertEqual(options, {"CCM_BENCH_ALL": "OFF", "CCM_BENCH_BASIC": "OFF", "CCM_BENCH_COMPARE": "OFF",
                                           "CCM_BENCH_NEAREST": "OFF", "CCM_BENCH_POWER": "ON" if "pow" in suites else "OFF",
                                           "CCM_BENCH_STANDARD_CAMPAIGN": "ON" if "standard" in suites else "OFF"})
                selection = [arg for arg in configure.args if str(arg).startswith("-DCCM_BENCHMARK_FUNCTION=")]
                self.assertEqual(selection[-1], f"-DCCM_BENCHMARK_FUNCTION={function or ''}")
                self.assertEqual(compile_targets.args, ("cmake", "--build", Path("build"), "--parallel", "--target",
                                                        *(SUITE_TARGETS[suite] for suite in suites)))


class PilotAllocation(unittest.TestCase):
    def design(self, candidate, reference, maximum=80, comparisons=True, paired=True, unpaired=()):
        with TemporaryDirectory() as temporary:
            pilot = Path(temporary)
            analysis = pilot / "analysis"
            analysis.mkdir()
            contrasts = [{"candidate": "public", "reference": "std", "test": True},
                         {"candidate": "public", "reference": "control", "test": False}]
            groups = [{"id": "ordinary", "contrasts": contrasts if comparisons and paired else []}]
            if unpaired:
                groups.append({"id": "hypot3", "contrasts": []})

            (analysis / "summary.json").write_text(json.dumps({"groups": groups}))
            with (analysis / "observations.csv").open("w", newline="") as stream:
                writer = csv.writer(stream)
                writer.writerow(("group", "implementation", "block", "ns_per_result"))
                for name, times in (("public", candidate), ("std", reference)):
                    for block, seconds in enumerate(times, start=1):
                        writer.writerow(("ordinary", name, block, seconds))

                for block, seconds in enumerate(unpaired, start=1):
                    writer.writerow(("hypot3", "public", block, seconds))

            return block_plan(pilot, 5, 40, maximum, comparisons)

    def test_correlated_noise_cancels_in_paired_ratio(self):
        reference = [2, 4, 1, 8, 2, 7]
        design = self.design([3 * x for x in reference], reference, unpaired=[1, 9, 1, 9, 1, 9])
        self.assertEqual(design["selected"], 40)
        self.assertEqual(design["contrasts"][0]["estimated_blocks"], 0)
        self.assertEqual(len(design["contrasts"]), 1)
        self.assertEqual(design["timings"], [])
        self.assertFalse(design["exceeds_cap"])

    def test_noisy_pilot_discloses_cap(self):
        design = self.design([1, 9, 1, 9, 1, 9], [1] * 6, maximum=48)
        self.assertEqual(design["selected"], 48)
        self.assertTrue(design["exceeds_cap"])

    def test_missing_pair_prevents_allocation(self):
        with self.assertRaisesRegex(ValueError, "Incomplete pilot pairing"):
            self.design([1, 2], [1, 2, 3])

    def test_timing_only_allocation_uses_variation_of_individual_means(self):
        design = self.design([1] * 6, [1, 9, 1, 9, 1, 9], maximum=48, comparisons=False)
        self.assertEqual(design["selected"], 48)
        self.assertTrue(design["exceeds_cap"])
        self.assertEqual(design["contrasts"], [])
        self.assertEqual(design["timings"][0]["estimated_blocks"], 0)
        self.assertEqual(design["target_relative_mean_half_width_pct"], 5)

    def test_enabled_comparisons_without_a_timing_peer_use_the_individual_mean(self):
        design = self.design([1, 9, 1, 9, 1, 9], [], maximum=48, paired=False)
        self.assertEqual(design["selected"], 48)
        self.assertEqual(design["contrasts"], [])
        self.assertEqual([entry["implementation"] for entry in design["timings"]], ["public"])
        self.assertEqual(design["target_relative_mean_half_width_pct"], 5)

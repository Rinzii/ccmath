from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from bencher import plan


class BencherJobs(unittest.TestCase):
    def test_batches_cover_guest_providers_and_keep_workloads_together(self):
        with TemporaryDirectory() as tmp:
            directory = Path(tmp)
            standard = directory / "ccm_benchmark_standard"
            power = directory / "ccm_benchmark_pow_study"
            legacy = directory / "ccm_benchmark_sqrt"
            for binary in (standard, power, legacy):
                binary.touch(mode=0o755)

            workloads = ["standard/f64/sinh", "standard/f64/sin", "standard/f64/sin.special", "standard/f32/cos"]
            names = {standard: [f"{workload}/{provider}/real_time" for workload in workloads
                                for provider in ("ccmath_public", "openlibm")],
                     power: ["pow/f32/cube/ccmath_public/real_time"],
                     legacy: ["BM_sqrt_ccm/8/real_time", "BM_sqrt_openlibm/8/real_time"]}

            def list_cases(binary, prefix=""):
                return [name for name in names[binary] if name.startswith(prefix)]

            with patch("bencher.list_cases", side_effect=list_cases), patch("bencher.CASES_PER_JOB", 2):
                jobs = plan(directory, "all")
                self.assertEqual(plan(directory, "standard"), [job for job in jobs if job[0] == standard.name])
                self.assertEqual(plan(directory, "pow"), [(power.name, "")])

            selected = [list_cases(directory / binary, prefix) for binary, prefix in jobs]
            self.assertTrue(all(0 < len(group) <= 2 for group in selected))
            self.assertCountEqual([name for group in selected for name in group], names[standard] + names[power] + names[legacy])

            names[standard] = [f"{workload}/{provider}/real_time" for workload in workloads
                               for provider in ("ccmath_public", "amd_libm", "ccmath_avx2")]
            names[legacy] = ["BM_sqrt_ccm/8/real_time", "BM_sqrt_amd_libm/8/real_time"]
            selected = [list_cases(directory / binary, prefix) for binary, prefix in jobs]
            self.assertTrue(all(selected))
            self.assertCountEqual([name for group in selected for name in group], names[standard] + names[power] + names[legacy])

    def test_comparison_batches_skip_workloads_without_external_peers(self):
        with TemporaryDirectory() as tmp:
            directory = Path(tmp)
            standard = directory / "ccm_benchmark_standard"
            power = directory / "ccm_benchmark_pow_study"
            legacy = directory / "ccm_benchmark_sqrt"
            for binary in (standard, power, legacy):
                binary.touch(mode=0o755)

            names = {standard: ["standard/f32/sin/ccmath_public/real_time",
                                "standard/f32/sin/ccmath_builtin/real_time",
                                "standard/f32/sinh/ccmath_public/real_time",
                                "standard/f32/sinh/musl/real_time"],
                     power: ["pow/f32/cube/ccmath_public/real_time",
                             "pow/f32/cube/multiply/real_time",
                             "pow/f32/grid/ccmath_public/real_time",
                             "pow/f32/grid/libmvec_sse2/real_time"],
                     legacy: ["BM_sqrt_ccm/8/real_time"]}

            def list_cases(binary, prefix=""):
                return [name for name in names[binary] if name.startswith(prefix)]

            with patch("bencher.list_cases", side_effect=list_cases):
                self.assertEqual(plan(directory, "standard"), [(standard.name, "")])
                jobs = plan(directory, "all", require_peer=True)

            selected = [name for binary, prefix in jobs for name in list_cases(directory / binary, prefix)]
            self.assertCountEqual(selected, names[standard][2:] + names[power][2:] + names[legacy])

    def test_comparison_plan_can_be_empty(self):
        with TemporaryDirectory() as tmp:
            directory = Path(tmp)
            (directory / "ccm_benchmark_standard").touch(mode=0o755)

            with patch("bencher.list_cases", return_value=["standard/f32/sin/ccmath_public/real_time"]):
                self.assertEqual(plan(directory, "standard", require_peer=True), [])

    def test_binary_must_list_every_planned_case_for_each_filter(self):
        with TemporaryDirectory() as tmp:
            binary = Path(tmp) / "ccm_benchmark_standard"
            binary.touch(mode=0o755)
            names = ["pow/f32/cube/ccmath_public/real_time", "pow/f64/cube/ccmath_public/real_time"]

            def incomplete_inventory(binary, prefix=""):
                return names if not prefix else []

            with patch("bencher.list_cases", side_effect=incomplete_inventory), patch("bencher.CASES_PER_JOB", 1):
                with self.assertRaises(ValueError):
                    plan(binary.parent, "standard")

    def test_duplicate_names_and_missing_registrations_are_rejected(self):
        with TemporaryDirectory() as tmp:
            directory = Path(tmp)
            with self.assertRaises(ValueError):
                plan(directory, "all")

            for suffix in ("pow_study", "standard"):
                (directory / f"ccm_benchmark_{suffix}").touch(mode=0o755)

            for names in ([], ["same"]):
                with self.subTest(names=names), patch("bencher.list_cases", return_value=names):
                    with self.assertRaises(ValueError):
                        plan(directory, "all")

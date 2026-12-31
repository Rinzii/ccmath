from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from bencher import benchmark_filter, plan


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
                                "standard/f32/sin/ccmath_generic/real_time",
                                "standard/f32/sinh/ccmath_public/real_time",
                                "standard/f32/sinh/musl/real_time",
                                "standard/f32/pow/ccmath_generic/real_time",
                                "standard/f32/pow/arm_libm/real_time"],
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

    def test_input_profiles_keep_common_and_hard_batches_separate(self):
        with TemporaryDirectory() as tmp:
            directory = Path(tmp)
            standard = directory / "ccm_benchmark_standard"
            power = directory / "ccm_benchmark_pow_study"
            legacy = directory / "ccm_benchmark_sqrt"

            for binary in (standard, power, legacy):
                binary.touch(mode=0o755)

            common = {standard: ["standard/f32/cos_ordinary", "standard/f32/sin_ordinary"],
                      power: ["pow/f32/ordinary", "pow/f32/integer_exponents", "pow/f32/fixed_3"]}
            hard = {standard: ["standard/f32/cos_hard", "standard/f32/sin_hard"],
                    power: ["pow/f32/wide_range", "pow/f32/large_exponents"]}
            names = {binary: [f"{workload}/{provider}/real_time" for workload in common[binary] + hard[binary]
                              for provider in ("ccmath_public", "openlibm")] for binary in common}
            names[standard].append("standard/f32/exp_hard/ccmath_public/real_time")
            names[legacy] = ["BM_sqrt_ccm/8/real_time"]

            def list_cases(binary, prefix=""):
                return [name for name in names[binary] if name.startswith(prefix)]

            with patch("bencher.list_cases", side_effect=list_cases):
                common_jobs = plan(directory, "all", require_peer=True, input_profile="common")
                hard_jobs = plan(directory, "all", require_peer=True, input_profile="hard")
                all_jobs = plan(directory, "all", require_peer=True)
                unpaired_jobs = plan(directory, "standard", input_profile="hard")

            self.assertCountEqual(all_jobs, common_jobs + hard_jobs)

            for jobs, workloads in ((common_jobs, common), (hard_jobs, hard)):
                prefix, = (prefix for binary, prefix in jobs if binary == standard.name)
                self.assertEqual(prefix, tuple(workload + "/" for workload in workloads[standard]))
                self.assertEqual(benchmark_filter(prefix), "^(" + "|".join(prefix) + ")")

            self.assertCountEqual([name for binary, prefix in unpaired_jobs
                                   for name in list_cases(directory / binary, prefix)],
                                  [name for name in names[standard] if "_hard/" in name])
            self.assertIn((legacy.name, ""), common_jobs)

            for jobs, workloads in ((common_jobs, common), (hard_jobs, hard)):
                selected = [name.rsplit("/", 2)[0] for binary, prefix in jobs if binary != legacy.name
                            for name in list_cases(directory / binary, prefix)]
                self.assertCountEqual(selected, [workload for cases in workloads.values()
                                                 for workload in cases for _ in range(2)])

    def test_gcem_jobs_select_only_paired_ccmath_and_gcem_cases(self):
        with TemporaryDirectory() as tmp:
            directory = Path(tmp)
            standard = directory / "ccm_benchmark_standard"
            power = directory / "ccm_benchmark_pow_study"
            legacy = directory / "ccm_benchmark_sqrt"

            for binary in (standard, power, legacy):
                binary.touch(mode=0o755)

            standard_workloads = {
                "sin_ordinary": ("ccmath_public", "ccmath_builtin", "ccmath_generic", "gcem", "openlibm"),
                "cos_ordinary": ("ccmath_public", "gcem"),
                "tan_ordinary": ("ccmath_builtin", "gcem"),
                "sin_hard": ("ccmath_public", "ccmath_generic", "gcem", "gcem_extension", "openlibm"),
                "cos_hard": ("ccmath_public", "ccmath_generic", "gcem_extension", "openlibm"),
                "abs_ordinary": ("gcem",),
            }
            names = {standard: [f"standard/f32/{workload}/{provider}/real_time"
                                for workload, providers in standard_workloads.items() for provider in providers],
                     power: [f"pow/f32/fixed_3/{provider}/real_time"
                             for provider in ("ccmath_public", "gcem", "gcem_integer", "openlibm")],
                     legacy: ["BM_sqrt_ccm/8/real_time"]}

            def list_cases(binary, prefix=""):
                return [name for name in names[binary] if name.startswith(prefix)]

            with patch("bencher.list_cases", side_effect=list_cases):
                peers = plan(directory, "all", require_peer=True)
                everything = plan(directory, "all")

            with patch("bencher.list_cases", side_effect=list_cases) as registered, patch("bencher.GCEM_CASES_PER_JOB", 4):
                special = plan(directory, "all", require_peer=True, provider_scope="gcem")
                self.assertEqual(special, plan(directory, "all", provider_scope="gcem"))
                hard = plan(directory, "all", input_profile="hard", provider_scope="gcem")

            self.assertTrue(all(call.args[0] != legacy for call in registered.call_args_list))

            def selected(jobs):
                return [list_cases(directory / binary, prefix) for binary, prefix in jobs]

            self.assertTrue(all("/ccmath_builtin/" not in name for jobs in (peers, everything, special)
                                for group in selected(jobs) for name in group))
            self.assertTrue(all("/gcem/" not in name and "/gcem_integer/" not in name
                                for jobs in (peers, everything) for group in selected(jobs) for name in group))
            self.assertFalse(any("/cos_ordinary/" in name or "/abs_ordinary/" in name
                                 for group in selected(peers) for name in group))
            self.assertTrue(all(0 < len(group) <= 4 for group in selected(special)))
            self.assertCountEqual([name for group in selected(special) for name in group], [
                *(f"standard/f32/{workload}/{provider}/real_time"
                  for workload in ("sin_ordinary", "cos_ordinary", "sin_hard")
                  for provider in ("ccmath_public", "gcem")),
                "standard/f32/sin_ordinary/ccmath_generic/real_time",
                "standard/f32/sin_hard/ccmath_generic/real_time",
                *(f"pow/f32/fixed_3/{provider}/real_time" for provider in ("ccmath_public", "gcem", "gcem_integer")),
            ])
            self.assertEqual(hard, [(standard.name, (
                "standard/f32/sin_hard/ccmath_generic/",
                "standard/f32/sin_hard/ccmath_public/",
                "standard/f32/sin_hard/gcem/",
            ))])

    def test_packed_filters_escape_and_anchor_workload_prefixes(self):
        self.assertEqual(benchmark_filter(("standard/f64/sin+1/", "standard/f64/cos.1/")),
                         r"^(standard/f64/sin\+1/|standard/f64/cos\.1/)")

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

            for names in ([], ["standard/f32/sin_ordinary/ccmath_public/real_time"]):
                with self.subTest(names=names), patch("bencher.list_cases", return_value=names):
                    with self.assertRaises(ValueError):
                        plan(directory, "all")

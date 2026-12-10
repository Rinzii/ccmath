from contextlib import redirect_stdout
from io import StringIO
from math import isfinite, sqrt
import os
from pathlib import Path
import shutil
import subprocess
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from compile_bench import FLAGS, ROOT, common_inputs, hard_inputs, measure, probe_modes, render_source, report, workloads


class CompileBenchmarks(unittest.TestCase):
    def test_default_pow_probes_emit_runtime_code_and_constant_data(self):
        compiler = shutil.which(os.environ.get("CXX", "c++"))
        nm = shutil.which("nm")
        if not compiler or not nm:
            self.skipTest("A C++ compiler and nm are required")

        row = next(workloads("ccm::pow"))
        with TemporaryDirectory() as directory:
            symbols = {}
            for mode in ("runtime", "constant-init"):
                source = Path(directory) / (mode + ".cpp")
                source.write_text(render_source(row, mode, 64), encoding="utf-8")
                object_file = source.with_suffix(".o")
                subprocess.run([compiler, *FLAGS, f"-I{ROOT / 'include'}",
                                str(source), "-o", str(object_file)], check=True)
                symbols[mode] = subprocess.check_output([nm, "-g", str(object_file)], text=True).splitlines()

        self.assertTrue(any("ccm_bench_runtime" in line and " T " in line for line in symbols["runtime"]))
        self.assertTrue(any(line.endswith("ccm_bench_constant_init") and (" R " in line or " S " in line)
                            for line in symbols["constant-init"]))

    def test_gcem_compile_screen_checks_the_paired_mean_for_each_workload(self):
        included = "compile/constant-init/pow"
        excluded = "compile/constant-init/sin"
        samples = {
            (included, "ccmath"): [80, 120],
            (included, "gcem"): [100, 150],
            (excluded, "ccmath"): [100, 100],
            (excluded, "gcem"): [120, 132],
        }
        with redirect_stdout(StringIO()) as diagnostic:
            benchmarks = report(samples, "c++ 1", 64)

        self.assertEqual([entry["parameters"]["implementation"] for entry in benchmarks[included]], ["ccmath", "gcem"])
        self.assertEqual(benchmarks[included][1]["measures"]["latency"]["mean"], 125)
        self.assertEqual([entry["parameters"]["implementation"] for entry in benchmarks[excluded]], ["ccmath"])
        self.assertIn("1.250x, retained", diagnostic.getvalue())
        self.assertIn("1.260x, omitted", diagnostic.getvalue())

    def test_compile_report_includes_median_and_sample_standard_deviation(self):
        runtime = "compile/runtime/pow"
        constant_init = "compile/constant-init/pow"
        samples = {(runtime, "ccmath"): [2, 4, 9], (constant_init, "ccmath"): [22]}
        benchmarks = report(samples, "c++ 1", 64)

        aggregate = benchmarks[runtime][0]["measures"]["latency"]
        self.assertEqual(set(aggregate), {"mean", "median", "std_dev"})
        self.assertEqual(aggregate["mean"], 5)
        self.assertEqual(aggregate["median"], 4)
        self.assertAlmostEqual(aggregate["std_dev"], sqrt(13))
        self.assertEqual(benchmarks[constant_init][0]["measures"]["latency"], {"mean": 22, "median": 22})

    def test_hard_input_profiles_preserve_runtime_probe_and_exercise_corner_ranges(self):
        self.assertEqual(probe_modes("all", "all"),
                         [("runtime", "common"), ("constant-init", "common"), ("constant-init", "hard")])
        self.assertEqual(probe_modes("all", "hard"), [("constant-init", "hard")])
        self.assertEqual(probe_modes("runtime", "hard"), [])

        count = 64
        for row in workloads(None):
            with self.subTest(workload=row["name"]):
                common = {tuple(common_inputs(row, index, count)) for index in range(count)}
                hard = {hard_inputs(row, index, count) for index in range(count)}
                self.assertEqual(len(hard), count)
                self.assertTrue(common.isdisjoint(hard))
                self.assertTrue(all(isfinite(value) for values in hard for value in values))

                binary32 = row["inputs"][0] == "f32"
                if row["symbol"] == "ccm::pow":
                    near_one = 2.0 ** (-17 if binary32 else -46)
                    self.assertTrue(all(0.0 < abs(base - 1.0) <= near_one and abs(exponent) > 8.0
                                        for base, exponent in hard))
                elif row["symbol"] == "ccm::sqrt":
                    lower = 2.0 ** (124 if binary32 else 1020)
                    upper = 2.0 ** (127 if binary32 else 1023)
                    self.assertTrue(all(lower < value < upper for (value,) in hard))
                else:
                    threshold = 2.0 ** (18 if binary32 else 20)
                    self.assertTrue(all(threshold < abs(value) < 8.0 * threshold for (value,) in hard))

    def test_failed_gcem_compile_is_omitted_from_the_hard_report(self):
        def compile_variant(command):
            if command[-1].endswith("-gcem.o"):
                raise subprocess.CalledProcessError(1, command)

            return 100

        row = next(workloads("ccm::sin"))
        with patch("compile_bench.compile_once", side_effect=compile_variant) as compile_call:
            with redirect_stdout(StringIO()) as diagnostic:
                benchmarks = measure([row], probe_modes("all", "hard"), "c++", "c++ 1", 64, 2, Path("gcem"))

        name = "compile/constant-init/sin_hard"
        self.assertEqual(list(benchmarks), [name])
        self.assertEqual([entry["parameters"]["implementation"] for entry in benchmarks[name]], ["ccmath"])
        self.assertEqual(compile_call.call_count, 4)
        self.assertIn("GCEM omitted", diagnostic.getvalue())

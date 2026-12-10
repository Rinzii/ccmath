from contextlib import redirect_stdout
from io import StringIO
import os
from pathlib import Path
import shutil
import subprocess
from tempfile import TemporaryDirectory
import unittest

from compile_bench import FLAGS, ROOT, render_source, report, workloads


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

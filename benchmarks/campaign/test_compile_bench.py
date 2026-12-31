from contextlib import redirect_stderr, redirect_stdout
from io import StringIO
from math import isfinite, sqrt
import os
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from compile_bench import FLAGS, ROOT, common_inputs, hard_inputs, is_gcc, main, measure, probe_modes, render_source, report
from compile_bench import supports_gcc_builtin, workloads
from registry import generic_symbol


class CompileBenchmarks(unittest.TestCase):
    def test_compile_cli_identifies_icpx_by_its_intel_release(self):
        def driver_version(command, **kwargs):
            outputs = {
                ("--version",): "Intel(R) oneAPI DPC++/C++ Compiler 2025.2.1 (2025.2.0.20250806)\nTarget: x86_64-unknown-linux-gnu\n",
                ("-dumpfullversion", "-dumpversion"): "21.0.0git\n",
            }

            return outputs[tuple(command[1:])]

        with TemporaryDirectory() as directory:
            args = ["compile_bench.py", "--compiler", "icpx", "--output", str(Path(directory) / "result.json")]

            with patch.object(sys, "argv", args), redirect_stdout(StringIO()):
                with patch("compile_bench.subprocess.check_output", side_effect=driver_version):
                    with patch("compile_bench.measure", return_value={}) as measure_call:
                        main()

        self.assertEqual(measure_call.call_args.args[3], "icpx 2025.2.1")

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

    def test_compile_report_keeps_gcem_metrics_at_or_above_the_paired_mean_reference(self):
        at_reference = "compile/constant-init/pow"
        above_reference = "compile/constant-init/sin"
        samples = {
            (at_reference, "ccmath"): [80, 120],
            (at_reference, "gcem"): [100, 150],
            (above_reference, "ccmath"): [100, 100],
            (above_reference, "gcem"): [120, 132],
        }

        with redirect_stdout(StringIO()) as diagnostic:
            benchmarks = report(samples, "c++ 1", 64)

        for name in (at_reference, above_reference):
            self.assertEqual([entry["parameters"]["implementation"] for entry in benchmarks[name]], ["ccmath", "gcem"])

        self.assertEqual(benchmarks[at_reference][1]["measures"]["latency"]["mean"], 125)
        slower_gcem = benchmarks[above_reference][1]["measures"]["latency"]
        self.assertEqual(slower_gcem["mean"], 126)
        self.assertEqual(slower_gcem["median"], 126)
        self.assertAlmostEqual(slower_gcem["std_dev"], sqrt(72))
        self.assertIn("1.250x, within 1.25x reference", diagnostic.getvalue())
        self.assertIn("1.260x, above 1.25x reference", diagnostic.getvalue())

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

    def test_control_uses_the_same_probe_without_math_library_code(self):
        row = next(workloads("ccm::pow"))

        for mode, profile in probe_modes("all", "all"):
            with self.subTest(mode=mode, profile=profile):
                control = render_source(row, mode, 8, "control", profile)
                ccmath = render_source(row, mode, 8, "ccmath", profile)
                gcem = render_source(row, mode, 8, "gcem", profile)
                expression = "return static_cast<double>(x);"
                self.assertEqual(
                    control,
                    ccmath.removeprefix('#include "ccmath/math/power/pow.hpp"\n\n')
                    .replace("return ccm::pow(x, y);", expression))
                self.assertEqual(
                    control,
                    gcem.removeprefix('#include "gcem.hpp"\n\n').replace("return gcem::pow(x, y);", expression))

    def test_direct_probes_use_generic_and_promote_mixed_pow(self):
        row = next(row for row in workloads("ccm::pow") if row["inputs"] == ["f64", "f32"])

        for mode in ("runtime", "constant-init"):
            with self.subTest(mode=mode):
                source = render_source(row, mode, 8, "ccmath_generic")
                self.assertIn('#include "ccmath/math/power/__pow/kernel.hpp"', source)
                self.assertIn("return ccm::_internal::gen::pow_gen(x, static_cast<double>(y));", source)
                self.assertNotIn("return ccm::pow(", source)

                with self.assertRaises(ValueError):
                    render_source(row, mode, 8, "ccmath_builtin")

    def test_direct_rounding_probes_select_the_requested_direction(self):
        for name, direction in (("floor", "eDownward"), ("trunc", "eTowardZero")):
            row = next(workloads(f"ccm::{name}", direct=True))

            for mode in ("runtime", "constant-init"):
                with self.subTest(operation=name, mode=mode):
                    source = render_source(row, mode, 8, "ccmath_generic")
                    self.assertIn('#include "ccmath/__internal/math/nearest/integral_round.hpp"', source)
                    fp = "ccm::_internal::support::fp"
                    self.assertIn(f"return {fp}::directional_round<{fp}::rounding_mode::{direction}>(x);", source)

    def test_direct_probes_include_existing_headers(self):
        for row in workloads(None, direct=True):
            with self.subTest(workload=row["name"]):
                source = render_source(row, "runtime", 8, "ccmath_generic")
                header = source.split('"')[1]
                self.assertTrue((ROOT / "include" / header).is_file(), header)

    def test_direct_compile_report_alternates_generic_peer_and_control(self):
        row = next(workloads("ccm::sin"))

        with patch("compile_bench.compile_once", return_value=100) as compile_call:
            with redirect_stdout(StringIO()) as diagnostic:
                benchmarks = measure([row], probe_modes("all", "all"), "c++", "c++ 1", 8, 2,
                                     Path("gcem"), direct_ccmath_paths=True, gcc_builtins=False)

        self.assertEqual(list(benchmarks), ["compile/runtime/sin", "compile/constant-init/sin", "compile/constant-init/sin_hard"])

        implementations = ["ccmath_generic", "gcem", "control"]

        for entries in benchmarks.values():
            self.assertEqual([entry["parameters"]["implementation"] for entry in entries], implementations)

        probes = [f"{case}-{impl}.o" for case in ("sin-runtime", "sin-constant-init", "sin_hard-constant-init")
                  for impl in implementations]
        self.assertEqual([Path(call.args[0][-1]).name for call in compile_call.call_args_list], probes + probes[::-1] + probes)
        self.assertIn("CCMath Generic (1.000x", diagnostic.getvalue())

    def test_gcc_builtin_matches_generic_result_type_casts_and_literals(self):
        for row in workloads(None, direct=True):
            name = row["symbol"].removeprefix("ccm::")
            suffix = "f" if row["outputs"] == ["f32"] else ""

            with self.subTest(workload=row["name"]):
                generic = render_source(row, "constant-init", 8, "ccmath_generic")
                builtin = render_source(row, "constant-init", 8, "gcc_builtin")
                self.assertEqual(builtin, generic.split("\n\n", 1)[1].replace(generic_symbol(name), f"__builtin_{name}{suffix}"))

                with self.assertRaisesRegex(ValueError, "constant initialization"):
                    render_source(row, "runtime", 8, "gcc_builtin")

    def test_gcc_detection_uses_driver_identity_and_retains_executable_version(self):
        for driver, banner, expected in (("g++", "Apple clang version 21.0.0", False),
                                         ("clang++", "clang version 18.1.3\nSelected GCC installation: /usr/lib/gcc", False),
                                         ("aarch64-linux-gnu-g++", "Target: aarch64-linux-gnu\ngcc version 15.2.0 (GCC)", True)):
            with self.subTest(driver=driver), patch("subprocess.check_output", return_value=banner):
                self.assertEqual(is_gcc(driver), expected)

        with TemporaryDirectory() as directory:
            args = ["compile_bench.py", "--compiler", "/usr/bin/g++-13", "--gcc-builtins", "--direct-ccmath-paths",
                    "--mode", "constant-init", "--output", str(Path(directory) / "timings.json")]

            with patch.object(sys, "argv", args), redirect_stdout(StringIO()):
                with patch("subprocess.check_output", side_effect=["g++-13 (Ubuntu) 13.3.0", "13.3.0"]):
                    with patch("compile_bench.measure", return_value={}) as probes:
                        main()

        self.assertEqual(probes.call_args.args[3], "g++-13 13.3.0")
        self.assertEqual(probes.call_args.kwargs, {"direct_ccmath_paths": True, "gcc_builtins": True})

    def test_gcc_comparison_is_strict_on_request_and_automatic_only_for_gcc(self):
        row = next(workloads("ccm::sin"))
        modes = probe_modes("all", "all")

        with patch("compile_bench.is_gcc", return_value=False), patch("compile_bench.compile_once", return_value=1):
            with self.assertRaisesRegex(ValueError, "requires GCC"):
                measure([row], modes, "g++", "g++ 4.2.1", 8, 1, None, direct_ccmath_paths=True, gcc_builtins=True)

            benchmarks = measure([row], modes, "g++", "g++ 4.2.1", 8, 1, None, direct_ccmath_paths=True)

            for entries in benchmarks.values():
                self.assertEqual([entry["parameters"]["implementation"] for entry in entries], ["ccmath_generic", "control"])
                self.assertNotIn("gcc_builtin_supported", entries[0]["parameters"])

        omissions = []

        with patch("compile_bench.is_gcc", return_value=True), patch("compile_bench.compile_once", return_value=1) as compile_call:
            with patch("compile_bench.supports_gcc_builtin", side_effect=[True, False]), redirect_stdout(StringIO()):
                benchmarks = measure([row], modes, "g++-13", "g++-13 13.3.0", 8, 2, None, direct_ccmath_paths=True, omissions=omissions)

        self.assertEqual(omissions, [{"name": "compile/constant-init/sin_hard", "implementation": "gcc_builtin",
                                      "reason": "Not a constant expression"}])
        probes = []

        for case, support in (("runtime/sin", None), ("constant-init/sin", "yes"), ("constant-init/sin_hard", "no")):
            mode, name = case.split("/")
            implementations = ["ccmath_generic", "gcc_builtin", "control"] if support == "yes" else ["ccmath_generic", "control"]
            params = [entry["parameters"] for entry in benchmarks["compile/" + case]]
            self.assertEqual([item["implementation"] for item in params], implementations)
            self.assertEqual(params[0].get("gcc_builtin_supported"), support)
            self.assertTrue(all("gcc_builtin_supported" not in item for item in params[1:]))
            probes.extend(f"{name}-{mode}-{impl}.o" for impl in implementations)

        commands = [call.args[0] for call in compile_call.call_args_list]
        self.assertEqual([Path(command[-1]).name for command in commands], probes + probes[::-1] + probes)
        self.assertTrue(all(command[:-3] == ["g++-13", *FLAGS, f"-I{ROOT / 'include'}"] for command in commands))

    def test_only_the_requested_builtin_constant_expression_error_is_unsupported(self):
        row = next(workloads("ccm::sin"))
        context = "probe.cpp:19:35:   in 'constexpr' expansion of 'evaluate(Input{1.0})'\n"
        error = "probe.cpp:15:25: error: '__builtin_sin(1.0e+0)' is not a constant expression\n"

        for status, stderr in ((0, ""), (1, context + error), (1, error + error), (1, ""), (1, error.replace("sin", "exp")),
                               (1, error + "probe.cpp:55: error: syntax error"), (1, "fatal error: missing header"), (-9, error)):
            with self.subTest(status=status, stderr=stderr), redirect_stderr(StringIO()):
                probe = subprocess.CompletedProcess(["g++-13"], status, stderr=stderr)

                with patch("subprocess.run", return_value=probe) as run:
                    if status == 1 and stderr in (context + error, error + error):
                        self.assertFalse(supports_gcc_builtin(["g++-13", *FLAGS], "probe.cpp", row))
                    elif status:
                        with self.assertRaises(subprocess.CalledProcessError):
                            supports_gcc_builtin(["g++-13", *FLAGS], "probe.cpp", row)
                    else:
                        self.assertTrue(supports_gcc_builtin(["g++-13", *FLAGS], "probe.cpp", row))

                self.assertIn("-fsyntax-only", run.call_args.args[0])
                self.assertEqual(run.call_args.kwargs["env"]["LC_ALL"], "C")

    def test_supported_gcc_builtin_failure_always_aborts(self):
        row = next(workloads("ccm::sin"))

        for failure in (1, 2, 3):
            attempts = 0

            def compile_variant(command):
                nonlocal attempts

                if command[-1].endswith("-gcc_builtin.o"):
                    attempts += 1

                    if attempts == failure:
                        raise subprocess.CalledProcessError(1, command)

                return 100

            with (self.subTest(failure=failure), patch("compile_bench.compile_once", side_effect=compile_variant),
                  patch("compile_bench.is_gcc", return_value=True), patch("compile_bench.supports_gcc_builtin", return_value=True),
                  self.assertRaises(subprocess.CalledProcessError)):
                measure([row], probe_modes("constant-init", "common"), "g++-13", "g++-13 13.3.0",
                        8, 2, None, direct_ccmath_paths=True, gcc_builtins=True)

    def test_generic_compile_failure_is_propagated(self):
        row = next(workloads("ccm::sin"))
        error = subprocess.CalledProcessError(1, ["c++"], stderr="probe.cpp:12: error: invalid syntax")

        with patch("compile_bench.compile_once", side_effect=error):
            with redirect_stderr(StringIO()) as diagnostics, self.assertRaises(subprocess.CalledProcessError):
                measure([row], probe_modes("runtime", "common"), "c++", "c++ 1", 8, 2, None,
                        direct_ccmath_paths=True)

        self.assertIn("error: invalid syntax", diagnostics.getvalue())

    def test_failed_gcem_compile_is_omitted_from_the_hard_report(self):
        def compile_variant(command):
            if command[-1].endswith("-gcem.o"):
                raise subprocess.CalledProcessError(1, command, stderr="probe.hpp:47:41: error: overflow\n")

            return 100

        row = next(workloads("ccm::sin"))
        omissions = []

        with patch("compile_bench.compile_once", side_effect=compile_variant) as compile_call:
            with redirect_stdout(StringIO()) as diagnostic:
                benchmarks = measure([row], probe_modes("all", "hard"), "c++", "c++ 1", 64, 2, Path("gcem"),
                                     gcc_builtins=False, omissions=omissions)

        name = "compile/constant-init/sin_hard"
        self.assertEqual(omissions, [{"name": name, "implementation": "gcem", "reason": "overflow"}])
        self.assertEqual(list(benchmarks), [name])
        self.assertEqual([entry["parameters"]["implementation"] for entry in benchmarks[name]], ["ccmath", "control"])
        self.assertEqual(compile_call.call_count, 7)
        self.assertIn("GCEM omitted", diagnostic.getvalue())

    def test_gcem_crash_or_failure_after_warmup_aborts_measurement(self):
        row = next(workloads("ccm::sin"))

        for failure, status in ((1, -9), (2, 1), (3, 1)):
            attempts = 0

            def compile_variant(command):
                nonlocal attempts

                if command[-1].endswith("-gcem.o"):
                    attempts += 1

                    if attempts == failure:
                        raise subprocess.CalledProcessError(status, command)

                return 100

            with self.subTest(failure=failure), patch("compile_bench.compile_once", side_effect=compile_variant):
                with self.assertRaises(subprocess.CalledProcessError):
                    measure([row], probe_modes("constant-init", "common"), "clang++-18", "clang++-18 18.1.3",
                            64, 2, Path("gcem"), direct_ccmath_paths=True, gcc_builtins=False)

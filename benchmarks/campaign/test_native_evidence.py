import json
import os
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

import bencher
import native_evidence


class NativeEvidenceTests(unittest.TestCase):
    def setUp(self):
        directory = TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.output = Path(directory.name)
        self.binary = self.output / "ccm_benchmark_standard"
        self.compiler = "/usr/bin/clang++-18"
        self.compile_compiler = "/usr/bin/g++-13"
        self.cases = [{"variant": "ccmath_generic", "symbol": "ccm::pow", "operation": "pow",
                       "workload": f"pow_{profile}", "input_types": ["f64", "f64"], "output_types": ["f64"]}
                      for profile in ("ordinary", "hard")]
        (self.output / "registration.json").write_text(json.dumps({"cases": self.cases}))

    def test_linux_host_uses_arm_cpu_identity_and_workflow_revision(self):
        variables = {"GITHUB_SHA": "e" * 40, "GITHUB_REF_NAME": "main", "BENCHER_WORKFLOW_URL": "run"}
        cpu = {"CPU implementer": "0x41", "CPU part": "0xd0c", "CPU revision": "1"}
        commands = ["ELF 64-bit LSB pie executable, ARM aarch64", "Ubuntu clang version 18.1.3", "aarch64-linux-gnu"]

        with (patch.dict(os.environ, variables), patch("platform.system", return_value="Linux"),
              patch("platform.machine", return_value="aarch64"), patch("environment.proc_fields", return_value=cpu),
              patch("environment.output", side_effect=commands)):
            host = native_evidence.host(self.binary, self.compiler)

        self.assertEqual(host["architecture"], "aarch64")
        self.assertEqual(host["compiler"], "clang 18.1.3")
        self.assertEqual(host["commit"], variables["GITHUB_SHA"])
        self.assertEqual(host["branch"], "main")
        self.assertEqual(host["runUrl"], "run")
        self.assertIn("CPU part 0xd0c", host["cpus"][0])
        self.assertTrue(host["collected"].endswith(" UTC"))

    def test_host_rejects_non_native_measurements(self):
        with patch("platform.machine", return_value="x86_64"), self.assertRaises(ValueError):
            native_evidence.host(self.binary, self.compiler)

        for commands in (["Mach-O executable x86_64"], ["Mach-O executable arm64", "gcc", "aarch64-linux-gnu"],
                         ["Mach-O executable arm64", "clang version 18.1.3", "x86_64-apple-darwin"]):
            with (self.subTest(commands=commands), patch("platform.machine", return_value="arm64"),
                  patch("platform.system", return_value="Darwin"), patch("environment.output", side_effect=commands),
                  self.assertRaises(ValueError)):
                native_evidence.host(self.binary, self.compiler)

    def test_linux_x64_requires_a_native_x64_binary(self):
        variables = {"GITHUB_SHA": "a" * 40, "GITHUB_REF_NAME": "main"}
        commands = ["ELF 64-bit LSB pie executable, x86-64", "Ubuntu clang version 18.1.3", "x86_64-linux-gnu"]

        with (patch.dict(os.environ, variables), patch("platform.system", return_value="Linux"),
              patch("platform.machine", return_value="x86_64"), patch("environment.proc_fields", return_value={"model name": "Intel Xeon"}),
              patch("environment.output", side_effect=commands)):
            host = native_evidence.host(self.binary, self.compiler, "x64")

        self.assertEqual(host["architecture"], "x64")
        self.assertEqual(host["cpus"][0], "Intel Xeon")

        with (patch("platform.machine", return_value="x86_64"), patch("platform.system", return_value="Linux"),
              patch("environment.output", return_value="ELF 64-bit LSB executable, ARM aarch64"), self.assertRaises(ValueError)):
            native_evidence.host(self.binary, self.compiler, "x64")

    def test_collection_keeps_separate_batches_and_uses_shared_settings(self):
        (self.output / "gcem.hpp").touch()
        plan = [(self.binary.name, "standard/f64/pow_hard/")]
        registered = "standard/f64/pow_hard/ccmath_generic/real_time"
        timing = {"context": {"compiler": "Clang 18.1.3"}, "benchmarks": [{"run_name": registered}]}
        compilation = {"compile/constant-init/pow_hard": [{"parameters": {"inputs": 64}}]}
        oracle = {"cases": [{"sample_class": "hard", "count": 4096}]}

        def run(command, check):
            self.assertTrue(check)

            if "--dump" in command:
                self.assertNotEqual(command[-1], self.output)

                return

            self.assertEqual(command[1], "--benchmark_filter=^standard/f64/pow_hard/")

            for flag in [*bencher.runtime_arguments(), "--benchmark_report_aggregates_only=true", "--benchmark_out_format=json"]:
                self.assertIn(flag, command)

            path = next(part.split("=", 1)[1] for part in command[1:] if part.startswith("--benchmark_out="))
            Path(path).write_text(json.dumps(timing))

        with (patch("native_evidence.host", return_value={"compiler": "clang 18.1.3"}),
              patch("environment.output", return_value="aarch64-linux-gnu") as target,
              patch("compile_bench.compiler_identification", return_value="g++-13 13.3.0") as identify,
              patch("compile_bench.measure", return_value=compilation) as measure,
              patch("bencher.plan", return_value=plan) as planner,
              patch("subprocess.check_output", return_value=registered + "\n") as list_cases,
              patch("subprocess.run", side_effect=run), patch("report_accuracy.analyze", return_value=oracle) as analyze):
            native_evidence.collect(self.binary, self.output, self.compiler, self.compile_compiler, "ccm::pow", "hard", "all", self.output)

        self.assertEqual([call.args[-2:] for call in planner.call_args_list], [("hard", "peers"), ("hard", "gcem")])
        self.assertTrue(all("--benchmark_list_tests=true" in call.args[0] for call in list_cases.call_args_list))
        target.assert_called_once_with([self.compile_compiler, "-dumpmachine"])
        identify.assert_called_once_with(self.compile_compiler)
        self.assertEqual(measure.call_args.args[1:], ([("constant-init", "hard")], self.compile_compiler, "g++-13 13.3.0",
                                                     64, bencher.COMPILE_REPETITIONS, self.output))
        self.assertTrue(measure.call_args.kwargs["direct_ccmath_paths"])
        self.assertTrue(measure.call_args.kwargs["gcc_builtins"])
        self.assertEqual(analyze.call_args.kwargs["profile"], "hard")
        self.assertFalse(analyze.call_args.args[0].exists())
        manifest = json.loads((self.output / "native.json").read_bytes())
        self.assertEqual(manifest["compiler"], "clang 18.1.3")
        self.assertEqual(manifest["runtimeRepetitions"], bencher.RUNTIME_REPETITIONS)
        self.assertEqual(manifest["compileRepetitions"], bencher.COMPILE_REPETITIONS)
        self.assertEqual(manifest["runtime"], [
            {"scope": scope, "file": f"runtime-{index}.json", "cases": [registered]}
            for index, scope in enumerate(("peers", "gcem"))
        ])
        self.assertEqual(manifest["compile"], ["compile-0.json"])
        self.assertEqual(manifest["accuracy"], ["accuracy.json"])
        self.assertEqual(json.loads((self.output / "compile-0.json").read_bytes()), compilation)
        self.assertEqual(json.loads((self.output / "accuracy.json").read_bytes()), oracle)

        for batch in manifest["runtime"]:
            self.assertEqual(json.loads((self.output / batch["file"]).read_bytes()), timing)

        with self.assertRaises(FileExistsError):
            native_evidence.collect(self.binary, self.output, self.compiler, self.compile_compiler)

    def test_rejects_mismatched_inputs_and_missing_headers(self):
        with self.assertRaises(ValueError):
            native_evidence.collect(self.binary, self.output, self.compiler, self.compile_compiler, "ccm::sin")

        with self.assertRaises(ValueError):
            native_evidence.collect(self.output / "ccm_benchmark_pow_study", self.output, self.compiler, self.compile_compiler)

        with self.assertRaises(ValueError):
            native_evidence.collect_compile(self.output, self.compile_compiler, "ccm::pow", "common", self.output)

        with patch("environment.output", return_value="x86_64-linux-gnu"), self.assertRaises(ValueError):
            native_evidence.collect_compile(self.output, self.compile_compiler, "ccm::pow", "common", None)

        self.assertFalse((self.output / "native.json").exists())

    def test_ineligible_profile_skips_the_dump(self):
        with patch("subprocess.run") as run:
            self.assertEqual(native_evidence.collect_accuracy(self.binary, self.output, self.cases[:1], "hard"), [])

        run.assert_not_called()

    def test_runtime_requires_registered_cases_and_matching_compiler(self):
        with (patch("bencher.plan", return_value=[(self.binary.name, "")]),
              patch("subprocess.check_output", return_value=""), self.assertRaises(ValueError)):
            native_evidence.collect_runtime(self.binary, self.output, "all", "peers", "clang 18.1.3")

        def mismatch(command, check):
            (self.output / "runtime-0.json").write_text(json.dumps({"context": {"compiler": "Clang 19.1.2"}}))

        with (patch("bencher.plan", return_value=[(self.binary.name, "")]),
              patch("subprocess.check_output", return_value="standard/f64/pow_hard/ccmath_generic/real_time"),
              patch("subprocess.run", side_effect=mismatch), self.assertRaises(ValueError)):
            native_evidence.collect_runtime(self.binary, self.output, "all", "peers", "clang 18.1.3")

        self.assertFalse((self.output / "native.json").exists())


if __name__ == "__main__":
    unittest.main()

import json
import os
import runpy
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from oracle_failures import completed_cases, ctest_failures

DRIVER = """import json
import os
from pathlib import Path
import sys

side = Path(__file__).with_name("side").read_text()
with open(os.environ["CALLS"], "a") as calls:
    print(side, file=calls)
status, report = json.loads(os.environ["RESULTS"])[side]
if report is not None and "CI_FAILURE_REPORT" in os.environ:
    Path(os.environ["CI_FAILURE_REPORT"]).write_text(report, encoding="utf-8")
sys.exit(status)
"""


class CompareMainTest(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.directory = Path(temporary.name).resolve()
        self.repository = self.directory / "repository"
        self.repository.mkdir()

        def git(*args):
            return subprocess.check_output(
                ["git", "-c", "user.name=CCMath CI", "-c", "user.email=ci@localhost", *args],
                cwd=self.repository, text=True,
            ).strip()

        git("init", "--quiet")
        ci = self.repository / ".github/ci"
        ci.mkdir(parents=True)
        (ci / "native-unit.py").write_text(DRIVER)
        side = ci / "side"
        side.write_text("main")
        git("add", ".github/ci")
        self.base = git("commit-tree", git("write-tree"), "-m", "Base")
        side.write_text("pr")
        git("add", ".github/ci/side")
        tree = git("write-tree")
        head = git("commit-tree", tree, "-p", self.base, "-m", "Change")
        merge = git("commit-tree", tree, "-p", self.base, "-p", head, "-m", "Merge")
        git("update-ref", "--no-deref", "HEAD", merge)

        self.runner = ci / "compare-main.py"
        shutil.copyfile(Path(__file__).with_name(self.runner.name), self.runner)

    def check_run(self, candidate, main, *, status, calls, inherited=False, base=None):
        with tempfile.TemporaryDirectory(dir=self.directory) as temporary:
            directory = Path(temporary)
            build = self.repository / "build-native"
            build.mkdir(exist_ok=True)
            previous = set(build.iterdir())
            output = directory / "outputs"
            trace = directory / "calls"
            env = {
                **os.environ, "CI_MAIN_BASE": self.base if base is None else base,
                "GITHUB_STEP_SUMMARY": str(directory / "summary"), "GITHUB_OUTPUT": str(output),
                "RUNNER_TEMP": temporary, "CALLS": str(trace), "CI_COMPARISON_BUILD_DIR": str(build),
                "RESULTS": json.dumps({"pr": candidate, "main": main}),
            }
            env.pop("CI_FAILURE_REPORT", None)
            run = subprocess.run([sys.executable, self.runner, "native-unit.py"], cwd=self.repository,
                                 env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, check=False)
            self.assertEqual(run.returncode, status, run.stdout)
            self.assertEqual(trace.read_text().splitlines(), calls)
            outputs = dict(line.split("=", 1) for line in output.read_text().splitlines()) if output.exists() else {}
            self.assertEqual(outputs.get("inherited") == "true", inherited)
            self.assertFalse(any(directory.glob("ccm-*")))

            if candidate[1] is None or base == "" or candidate[0] == 0:
                self.assertNotIn("comparison_dir", outputs)
                self.assertEqual(set(build.iterdir()), previous)

                return

            archive = Path(outputs["comparison_dir"])
            self.assertEqual(set(build.iterdir()) - previous, {archive})
            expected = {"pr.json": candidate[1]}

            if main is not None and (main[1] is not None or main[0] == 0):
                expected[f"main-{self.base}.json"] = main[1] if main[1] is not None else "[]"

            self.assertEqual({p.name: p.read_text().strip() for p in archive.iterdir()}, expected)

    def test_compares_individual_failures_including_multiplicity(self):
        first = "ccmath-simple-power Pow.SpecialCases assertion one"
        second = "ccmath-simple-power Pow.SpecialCases assertion two"

        for candidate, main, inherited in (
            ([first], [first], True),
            ([first, second], [first], False),
            ([first, first], [first], False),
            ([first], [second, first], True),
        ):
            with self.subTest(candidate=candidate, main=main):
                self.check_run((1, json.dumps(candidate)), (1, json.dumps(main)),
                               status=0 if inherited else 1, calls=["pr", "main"], inherited=inherited)

    def test_requires_comparable_main_failures(self):
        for main in ((0, None), (1, None), (1, "{"), (1, '{"failure":1}'), (1, "[]"), (2, '["failure"]')):
            with self.subTest(main=main):
                self.check_run((1, '["failure"]'), main, status=1, calls=["pr", "main"])

    def test_skips_replay(self):
        for candidate, base, status in (
            ((1, '["failure"]'), "0" * len(self.base), 1),
            ((1, None), self.base, 1),
            ((3, None), "", 3),
            ((0, None), self.base, 0),
        ):
            with self.subTest(candidate=candidate, base=base):
                self.check_run(candidate, None, base=base, status=status, calls=["pr"])


class OracleReportTest(unittest.TestCase):
    def test_pow_search_reports_numeric_failures_only(self):
        check = runpy.run_path(str(Path(__file__).with_name("check-oracles.py")))
        executables = {"ccmath-rigorous-pow-search": Path(sys.executable)}
        event = {
            "event_kind": "mpfr_hard_failure",
            "base_bits": "0x527df6c5346302cd",
            "exponent_bits": "0xbd79c86b06346640",
            "actual_bits": "0x3fefffffffd68bd1",
            "expected_bits": "0x3fefffffffd68bd2",
            "rounding_mode": "FE_TONEAREST",
        }
        split = {**event, "event_kind": "no_majority"}

        def search(command, *, cwd, **kwargs):
            (cwd / "pow-search-results.json").write_text(json.dumps(events))

            return subprocess.CompletedProcess(command, status)

        with tempfile.TemporaryDirectory() as build, patch("subprocess.run", side_effect=search):
            for status, events, count in ((1, [event], 1), (1, [split], 0), (1, [], 0), (2, [event], 0)):
                with self.subTest(status=status, events=events):
                    signatures = []
                    passed = check["run_direct"](Path(build), executables, "search", "pow-search", [], [], signatures)
                    self.assertFalse(passed)
                    self.assertEqual(len(signatures), count)


class TimeoutReportTest(unittest.TestCase):
    def test_named_timeout_prevents_either_driver_from_reporting_comparable_failures(self):
        unit = runpy.run_path(str(Path(__file__).with_name("native-unit.py")))

        with tempfile.TemporaryDirectory() as temporary:
            directory = Path(temporary)
            report = directory / "ctest.xml"
            report.write_text(
                '<testsuite failures="1" errors="0"><testcase name="tgamma" status="fail">'
                '<failure message="Timeout"/></testcase><testcase name="pow" status="run"/></testsuite>'
            )
            expected = {"tgamma": {}, "pow": {}}
            cases = completed_cases(report, expected, 8)
            self.assertEqual(ctest_failures(cases, directory, expected, "trace"), [])

            unit["write_assertion_report"](directory / "failures.json", report, expected, directory)
            self.assertFalse((directory / "failures.json").exists())


if __name__ == "__main__":
    unittest.main()

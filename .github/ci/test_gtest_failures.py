from contextlib import chdir
import os
from pathlib import Path
import runpy
import subprocess
import tempfile
import unittest
from unittest.mock import patch
import xml.etree.ElementTree as ET

from gtest_failures import assertion_signatures


class GoogleTestFailureTest(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.enterContext(chdir(temporary.name))
        self.source = Path("kernel_test.cpp")
        self.original = "TEST(Kernel, Abs) {\nSCOPED_TRACE(input);\ncheck(input);\nEXPECT_EQ(actual, expected);\n}\n"
        self.source.write_text(self.original)
        self.helper = Path("ulp_suite.hpp")
        self.helper.write_text('template<class T> void check(T input) {\nSCOPED_TRACE(input);\n'
                               'SCOPED_TRACE(UnaryComparisonTrace(input, caller_file, caller_line));\n'
                               'SCOPED_TRACE(::testing::Message() << "comparison=" << kind << CCM_TEST_TRACE_CALLER);\n'
                               'EXPECT_EQ(actual, expected);\n}\n')
        self.power = Path("power_test.cpp")
        self.power.write_text("TEST(Kernel, Abs) {\nSCOPED_TRACE(base);\ncheck(pow(base));\ncheck(pow_gen(base));\n}\n")

        def git(*args):
            return subprocess.check_output(["git", "-c", "user.name=CCMath CI", "-c", "user.email=ci@localhost", *args],
                                           text=True).strip()

        git("init", "--quiet")
        git("add", self.source, self.helper, self.power)
        base = git("commit-tree", git("write-tree"), "-m", "Base")
        self.enterContext(patch.dict(os.environ, CI_MAIN_BASE=base))

    def signatures(self, assertion_line=4, trace_line=2, value="1.25", source=None, windows=False, trace_source=None,
                   assertion_source=None, comparison_line=None):
        file = (source or self.source).resolve()
        trace_file = (trace_source or file).resolve()
        failure = f"{(assertion_source or file).resolve()}:{assertion_line}\nExpected equality of actual and expected"
        if trace_line is not None:
            trace = f"{trace_file}({trace_line})" if windows else f"{trace_file}:{trace_line}"
            failure += f"\nGoogle Test trace:\n{trace}: {value}\n"
            if comparison_line is not None:
                failure += f"{self.helper.resolve()}:4: comparison=double caller={file}:{comparison_line}\n"

        execution = ET.Element("testsuites", failures="1", errors="0")
        suite = ET.SubElement(execution, "testsuite", name="Kernel")
        case = ET.SubElement(suite, "testcase", classname="Kernel", name="Abs", file=str(file),
                             line=str(file.read_text().splitlines().index("TEST(Kernel, Abs) {") + 1),
                             status="run", result="completed")
        ET.SubElement(case, "failure", message=failure)
        report = Path("result.xml")
        ET.ElementTree(execution).write(report)
        return assertion_signatures("native", report)

    def test_swapped_untraced_template_failures_cannot_be_waived(self):
        for specialization in ("float", "double"):
            self.source.write_text(self.original + f"check(KernelAbs<{specialization}>{{}});\n")
            with self.subTest(specialization=specialization), self.assertRaises(ValueError):
                self.signatures(trace_line=None)

    def test_inherited_lines_move_including_msvc_trace_locations(self):
        baseline = self.signatures()
        self.source.write_text("prefix\n" + self.original)
        self.assertEqual(self.signatures(assertion_line=5, trace_line=3, windows=True), baseline)
        self.assertNotEqual(self.signatures(5, 3, "2.5"), baseline)

        self.source.write_text(self.original.replace("check(input);\n", ""))
        self.assertEqual(self.signatures(assertion_line=3, trace_line=2), baseline)

    def test_shared_template_needs_type_exact_input_and_call_site(self):
        with self.assertRaises(ValueError):
            self.signatures(trace_source=self.helper)

        def traced(kind, line):
            value = f"unary={kind} input=0x1.4p+0 caller={self.source.resolve()}:{line}"
            return self.signatures(trace_line=3, trace_source=self.helper, value=value)

        baseline = traced("double", 3)
        self.assertNotEqual(baseline, traced("float", 3))
        self.assertNotEqual(baseline, traced("double", 2))
        with self.assertRaises(ValueError):
            traced("other", 3)
        with self.assertRaises(ValueError):
            traced("double", 5)

    def test_changed_assertion_and_trace_are_not_mapped_to_main(self):
        for old, new in (("actual, expected", "expected, actual"), ("TRACE(input)", "TRACE(value)")):
            self.source.write_text(self.original.replace(old, new))
            with self.subTest(change=new), self.assertRaises(ValueError):
                self.signatures()

    def test_public_and_generic_backend_share_inputs_and_assertion_but_have_distinct_callers(self):
        def power(line):
            return self.signatures(source=self.power, assertion_source=self.helper, assertion_line=5, comparison_line=line)

        with self.assertRaises(ValueError):
            power(None)
        self.assertNotEqual(power(3), power(4))

    def test_new_file_and_label_only_trace_cannot_be_waived(self):
        added = Path("added_test.cpp")
        added.write_text(self.original)
        with self.assertRaises(ValueError):
            self.signatures(source=added)

        with self.assertRaises(ValueError):
            self.signatures(value="first group")

    def test_identical_diagnostic_overlay_uses_main_anchor_and_exact_inputs(self):
        extra = 'SCOPED_TRACE(::testing::Message() << "backend=pow_gen base=" << base << " exponent=" << exponent << CCM_TEST_TRACE_CALLER);\n'
        inputs = "backend=pow_gen base=0x8.000000000000001p-3 exponent=-0xap+4000"
        instrumented = self.original.replace("check(input);", extra + "check(input);")
        self.source.write_text(instrumented)
        def traced(line, value):
            return self.signatures(line + 1, line - 1, f"{value} caller={self.source.resolve()}:{line}")

        baseline = traced(4, inputs)
        self.source.write_text("prefix\n" + instrumented)
        self.assertEqual(traced(5, inputs), baseline)
        self.assertNotEqual(traced(5, inputs.replace("001p", "002p")), baseline)

        with self.assertRaises(ValueError):
            traced(5, "backend=pow_gen base=0x1p+2")


class DiagnosticOverlayTest(unittest.TestCase):
    def test_modified_header_or_logger_leaves_historical_base_intact(self):
        comparison = runpy.run_path(str(Path(__file__).with_name("compare-main.py")))
        digest = comparison["diagnostic_digest"]
        with tempfile.TemporaryDirectory() as temporary:
            workspace, base = (Path(temporary) / name for name in ("pr", "main"))
            workspace.mkdir()
            base.mkdir()
            for name in ("header", "logger"):
                (workspace / name).write_text(name)
            (base / "header").write_text("historical")
            files = [(name, digest(base / name), digest(workspace / name)) for name in ("header", "logger")]
            with patch.dict(comparison["DIAGNOSTICS"], {"native-oracles.py": files}):
                for name in ("header", "logger"):
                    (workspace / name).write_text("modified")
                    comparison["enable_failure_diagnostics"](workspace, base, "native-oracles.py")
                    self.assertEqual((base / "header").read_text(), "historical")
                    self.assertFalse((base / "logger").exists())
                    (workspace / name).write_text(name)

                comparison["enable_failure_diagnostics"](workspace, base, "native-oracles.py")
                for name in ("header", "logger"):
                    self.assertEqual((base / name).read_text(), name)


if __name__ == "__main__":
    unittest.main()

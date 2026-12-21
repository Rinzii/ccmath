from pathlib import Path
import runpy
import unittest
import xml.etree.ElementTree as ET


native = runpy.run_path(Path(__file__).with_name("native-unit.py"))


class GoogleTestExecutionTest(unittest.TestCase):
    def setUp(self):
        self.registered = ET.Element("testsuites")
        self.execution = ET.Element("testsuites")
        self.case("Power", "Completed")

    def case(self, suite, name, status="run", result="completed", reason=None):
        for document in (self.registered, self.execution):
            group = document.find(f"testsuite[@name='{suite}']")
            if group is None:
                group = ET.SubElement(document, "testsuite", name=suite)
            case = ET.SubElement(group, "testcase", name=name)
        case.attrib.update(classname=suite, status=status, result=result)
        if reason is not None:
            ET.SubElement(case, "skipped", message=f"power_test.cpp:23\n{reason}\n")
        return case

    def verify(self, digits=53, mode="default", msvc=False, target="ccmath-simple-power"):
        skips = native["allowed_power_skips"](digits, mode, msvc)
        native["verify_google_test_cases"](target, self.registered, self.execution, skips)

    def test_skipped_enabled_case_with_a_completed_sibling(self):
        self.case("Power", "NewlySkipped", result="skipped", reason="x87 80-bit long double required")
        with self.assertRaises(ValueError):
            self.verify()

    def test_signed_integer_boundary_must_run_on_x87(self):
        self.case("PowlLd80SpecialCases", "InfiniteBaseAtSignedIntegerBoundary", result="skipped",
                  reason="x87 80-bit long double required")
        self.verify(digits=53)
        self.verify(digits=113)
        with self.assertRaises(ValueError):
            self.verify(digits=64)

    def test_unsupported_tier_only_skips_known_long_double_formats(self):
        for name in ("DetectsUnknownFormat", "PolicySelectsFallbackOrUnsupported"):
            self.case("PowlUnsupportedTier", name, result="skipped", reason="unknown long double required")

        for digits in (53, 64, 113):
            with self.subTest(digits=digits):
                self.verify(digits=digits)

        with self.assertRaises(ValueError):
            self.verify(digits=106)

    def test_binary128_native_policy_cannot_skip(self):
        self.case("PowlFallbackPolicy", "Ld128UsesNativePrecision", result="skipped",
                  reason="unknown long double required")

        for mode in ("default", "strict-powl", "deterministic"):
            with self.subTest(mode=mode), self.assertRaises(ValueError):
                self.verify(digits=113, mode=mode)

    def test_skip_must_match_the_case_reason_abi_mode_and_compiler(self):
        skipped = self.case("PowlLd80BoundedInt", "SignedZeroResults", result="skipped",
                            reason="x87 80-bit long double required")
        self.verify()
        with self.assertRaises(ValueError):
            self.verify(digits=64)
        with self.assertRaises(ValueError):
            self.verify(target="ccmath-simple-basic")
        skipped.find("skipped").set("message", "power_test.cpp:23\nother reason\n")
        with self.assertRaises(ValueError):
            self.verify()
        skipped.remove(skipped.find("skipped"))
        skipped.set("result", "completed")

        self.case("PowDeterministic", "DisabledWithoutFlag", result="skipped",
                  reason="CCMATH_ENABLE_DETERMINISTIC is OFF; deterministic guarantees are not in effect.")
        self.verify()
        with self.assertRaises(ValueError):
            self.verify(mode="deterministic")
        self.case("CcmathPowerTests", "PowZeroPoleRaisesDivByZero", result="skipped",
                  reason="fenv exception flags are not reliable under MSVC")
        self.verify(msvc=True)
        with self.assertRaises(ValueError):
            self.verify()

    def test_only_the_explicitly_disabled_exhaustive_case_can_be_suppressed(self):
        self.case("CcmathPowerUlpTests", "DISABLED_PowGenFloatExhaustiveMantissa", "notrun", "suppressed")
        self.verify()
        self.case("CcmathPowerUlpTests", "DISABLED_Ordinary", "notrun", "suppressed")
        with self.assertRaises(ValueError):
            self.verify()

    def test_duplicate_missing_and_incomplete_cases_fail_but_completed_assertions_are_valid(self):
        case = self.case("Power", "Assertion")
        ET.SubElement(case, "failure", message="Values differ")
        self.verify()
        case.set("result", "")
        with self.assertRaises(ValueError):
            self.verify()
        case.set("result", "completed")
        for document in (self.execution, self.registered):
            suite = document.find("testsuite")
            duplicate = ET.SubElement(suite, "testcase", case.attrib)
            with self.assertRaises(ValueError):
                self.verify()
            suite.remove(duplicate)
        self.execution.find("testsuite").remove(case)
        with self.assertRaises(ValueError):
            self.verify()


if __name__ == "__main__":
    unittest.main()

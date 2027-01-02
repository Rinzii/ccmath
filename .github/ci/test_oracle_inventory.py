import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
import xml.etree.ElementTree as ET

from native_cmake import unbuilt_tests
from oracle_failures import completed_cases


class QuickCampaignTest(unittest.TestCase):
    def test_unbuilt_campaigns_without_ctest_commands(self):
        target = "ccmath-rigorous-mpfr-unary"
        binary = target + ".exe"
        aliases = {target + "-log-double", target + "-exp-float"}
        tests = [{"name": name, "properties": [{"name": "REQUIRED_FILES", "value": ["Release/" + binary]}]}
                 for name in aliases]
        tests.append({"name": "ccmath-rigorous-mpfr-pow", "command": ["Release/ccmath-rigorous-mpfr-pow.exe"]})
        tests.append({"name": "ccmath-rigorous-mpfr-fma", "properties": []})
        targets = {target: {"nameOnDisk": binary}}
        self.assertEqual(unbuilt_tests(tests, targets, {target}), aliases | {target})

    def test_extended_campaign_can_only_skip_on_double_shaped_long_double(self):
        powl = "ccmath-rigorous-mpfr-powl"
        extended = "ccmath-rigorous-mpfr-extended"
        suite = ET.Element("testsuite")
        skipped = ET.SubElement(suite, "testcase", name=extended, status="notrun")
        reason = ET.SubElement(skipped, "skipped", message="SKIP_RETURN_CODE=77")
        harness = ET.SubElement(suite, "testcase", name=powl, status="run")
        output = ET.SubElement(harness, "system-out")

        with TemporaryDirectory() as temporary:
            report = Path(temporary) / "ctest.xml"

            for abi in ("x87_float80 digits=64 max_exponent=16384", "ieee_binary128 digits=113 max_exponent=16384"):
                output.text = f"powl MPFR harness format={abi} rounding_modes=4"
                ET.ElementTree(suite).write(report)

                with self.subTest(abi=abi), self.assertRaises(ValueError):
                    completed_cases(report, {powl, extended}, 0)

            output.text = "powl MPFR harness format=double_shaped digits=53 max_exponent=1024 rounding_modes=4"
            ET.ElementTree(suite).write(report)
            completed_cases(report, {powl, extended}, 0)

            reason.set("message", "SKIP_RETURN_CODE=0")
            ET.ElementTree(suite).write(report)

            with self.assertRaises(ValueError):
                completed_cases(report, {powl, extended}, 0)

            ET.SubElement(skipped, "skipped", message="SKIP_RETURN_CODE=77")
            ET.ElementTree(suite).write(report)

            with self.assertRaises(ValueError):
                completed_cases(report, {powl, extended}, 0)

    def test_completed_inventory_rejects_a_missing_or_repeated_campaign(self):
        expected = {"ccmath-rigorous-conformance", "ccmath-rigorous-mpfr-unary-log-double"}

        with TemporaryDirectory() as temporary:
            report = Path(temporary) / "ctest.xml"

            for names in ([], [min(expected)], [min(expected), min(expected)]):
                with self.subTest(names=names):
                    suite = ET.Element("testsuite")

                    for name in names:
                        ET.SubElement(suite, "testcase", name=name, status="run")

                    ET.ElementTree(suite).write(report)

                    with self.assertRaises(ValueError):
                        completed_cases(report, expected, 0)

    def test_quick_registrations_and_execution(self):
        driver = Path(__file__).with_name("native-oracles.py").resolve()

        with TemporaryDirectory() as temporary:
            source = Path(temporary)
            (source / "campaign.cpp").write_text("int main() { return 0; }\n")
            (source / "CMakeLists.txt").write_text("""
cmake_minimum_required(VERSION 3.20)
project(OracleInventory CXX)
enable_testing()
foreach(backend mpfr coremath)
  foreach(fn pow powf)
    set(name "ccmath-rigorous-${backend}-${fn}")
    add_executable(${name} campaign.cpp)
    set(program ${name})
    set(labels "rigorous;${backend}")
    if(fn STREQUAL "pow")
      set(log "${backend}-pow-double")
    else()
      set(log "${backend}-powf")
    endif()
    if(backend STREQUAL "mpfr")
      set(args --mode=quick --path=public_default --log-output=${log}-public_default.json)
    else()
      set(args --mode=quick --path=generic_runtime --rounding-modes=all --log-output=${log}-generic_runtime.json)
    endif()
    if(backend STREQUAL "coremath" AND fn STREQUAL "powf")
      if("$ENV{ORACLE_FIXTURE}" STREQUAL "program")
        set(program ccmath-rigorous-mpfr-powf)
      elseif("$ENV{ORACLE_FIXTURE}" STREQUAL "arguments")
        set(args --mode=quick)
      elseif("$ENV{ORACLE_FIXTURE}" STREQUAL "backend")
        set(labels "rigorous;mpfr")
      endif()
    endif()
    add_test(NAME ${name} COMMAND ${program} ${args})
    set_tests_properties(${name} PROPERTIES LABELS "${labels}")
  endforeach()
endforeach()
if("$ENV{ORACLE_FIXTURE}" STREQUAL "disabled")
  set_tests_properties(ccmath-rigorous-coremath-powf PROPERTIES DISABLED TRUE)
elseif("$ENV{ORACLE_FIXTURE}" STREQUAL "skipped")
  set_tests_properties(ccmath-rigorous-coremath-powf PROPERTIES SKIP_RETURN_CODE 0)
endif()
""")

            if os.name != "nt":
                run = subprocess.run([sys.executable, driver, "no-builtin", "--quick", "--build-dir", "no-builtin"], cwd=source,
                                     env={k: v for k, v in os.environ.items() if k != "CI_FAILURE_REPORT"},
                                     capture_output=True, text=True)
                self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
                commands = source / "no-builtin" / "compile_commands.json"
                self.assertIn("-fno-builtin", commands.read_text())

            for variant in ("valid", "disabled", "program", "arguments", "backend", "skipped"):
                for reporting in (False, True):
                    with self.subTest(variant=variant, reporting=reporting):
                        env = {**os.environ, "ORACLE_FIXTURE": variant}
                        env.pop("CI_FAILURE_REPORT", None)
                        report = source / f"{variant}.json"

                        if reporting:
                            env["CI_FAILURE_REPORT"] = str(report)

                        run = subprocess.run([sys.executable, driver, "default", "--quick"], cwd=source,
                                             env=env, capture_output=True, text=True)
                        self.assertEqual(run.returncode == 0, variant == "valid", run.stdout + run.stderr)
                        self.assertFalse(report.exists())

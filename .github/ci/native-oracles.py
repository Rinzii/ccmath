import argparse
import json
import os
import platform
import shlex
import subprocess
import sys
import tempfile
from pathlib import Path

from native_cmake import (
    request_codemodel,
    test_executables,
    test_pattern,
    unbuilt_tests,
)
from oracle_failures import completed_cases, report_failures


def verify_fma(build, enabled):
    commands = json.loads((build / "compile_commands.json").read_text())
    pow_compile = next(c for c in commands if c["file"].endswith("/mpfr_pow_double.cpp"))
    arguments = shlex.split(pow_compile["command"])
    output_flag = arguments.index("-o")
    del arguments[output_flag:output_flag + 2]
    arguments.remove("-c")
    arguments += ["-dM", "-E"]
    macros = subprocess.check_output(arguments, cwd=pow_compile["directory"], text=True)
    definitions = {line.split()[1] for line in macros.splitlines() if line.startswith("#define ")}

    for macro in ("__FMA__", "CCMATH_HAS_SCALAR_FMA3"):
        if (macro in definitions) != enabled:
            raise ValueError(f"The pow oracle's {macro} does not match FMA={enabled}")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("mode", choices=["default", "no-builtin", "force-fma", "no-fma"])
    parser.add_argument("--quick", action="store_true")
    parser.add_argument("--standard", type=int, default=20)
    parser.add_argument("--build-dir", type=Path, default=Path("build-rigorous"))
    parser.add_argument("--coremath-root", type=Path, default=Path("coremath-prefix"))
    args = parser.parse_args()
    destination = os.environ.get("CI_FAILURE_REPORT")

    if destination:
        destination = Path(destination)

        if not destination.is_absolute():
            raise ValueError("CI_FAILURE_REPORT must be an absolute path")

        if destination.exists():
            raise FileExistsError(destination)

    build = args.build_dir.resolve()
    request_codemodel(build)
    windows = platform.system() == "Windows"
    cross_libm = args.mode == "default" and not args.quick
    configure = ["cmake", "-S", ".", "-B", build]

    if windows:
        configure += ["-A", "x64"]
        manifest = Path("cmake/vcpkg").resolve()

        if (manifest / "vcpkg.json").is_file():
            configure += [
                f"-DCMAKE_TOOLCHAIN_FILE={Path(os.environ['VCPKG_ROOT']) / 'scripts/buildsystems/vcpkg.cmake'}",
                f"-DVCPKG_MANIFEST_DIR={manifest}",
            ]

            if installed := os.environ.get("VCPKG_INSTALLED_DIR"):
                configure.append(f"-DVCPKG_INSTALLED_DIR={Path(installed).resolve()}")
    else:
        configure += ["-G", "Ninja", "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON"]

    configure += [
        "-DCMAKE_BUILD_TYPE=Release", f"-DCMAKE_CXX_STANDARD={args.standard}", "-DCMAKE_CXX_STANDARD_REQUIRED=ON",
        f"-DCCMATH_DESIRED_CXX_STANDARD=cxx_std_{args.standard}", "-DCCMATH_BUILD_EXAMPLES=OFF",
        "-DCCMATH_BUILD_TESTS=ON", "-DCCMATH_BUILD_SIMPLE_TESTS=OFF", "-DCCMATH_BUILD_RIGOROUS_TESTS=ON",
        "-DCCMATH_ENABLE_MPFR_TESTS=ON", "-DCCMATH_ENABLE_SEARCH_TOOLS=ON",
        "-DCCMATH_ENABLE_COREMATH_TESTS=ON", f"-DCCMATH_COREMATH_ROOT={args.coremath_root.resolve()}",
        f"-DCCMATH_ENABLE_CROSS_LIBM_TESTS={'ON' if cross_libm else 'OFF'}",
        f"-DCCMATH_TEST_FORCE_FMA={'ON' if args.mode == 'force-fma' else 'OFF'}",
        f"-DCCMATH_TEST_DISABLE_FMA={'ON' if args.mode == 'no-fma' else 'OFF'}",
        "-DCCMATH_ENABLE_AGGRESSIVE_WARNINGS=ON", "-DCCMATH_ENABLE_WARNINGS_AS_ERRORS=ON",
        f"-DCCMATH_ORACLE_LOG_ROOT={build / 'oracle-logs'}",
    ]

    if args.mode == "no-builtin":
        configure.append("-DCMAKE_CXX_FLAGS=-fno-builtin")

    print(subprocess.list2cmdline([str(v) for v in configure]), flush=True)
    subprocess.run(configure, check=True)

    if args.mode in ("force-fma", "no-fma"):
        verify_fma(build, args.mode == "force-fma")

    command = ["cmake", "--build", build, "--config", "Release", "--parallel", "4"]
    ctest = ["ctest", "--test-dir", build, "-C", "Release", "--output-on-failure", "--no-tests=error", "-L", "rigorous"]
    quick_tests = [
        "ccmath-rigorous-mpfr-pow", "ccmath-rigorous-mpfr-powf",
        "ccmath-rigorous-coremath-pow", "ccmath-rigorous-coremath-powf",
    ]
    executables = test_executables(build, "Release", "ccmath-rigorous-")
    targets = quick_tests if args.quick else executables
    keep_going = [] if windows else ["--", "-k0"]
    compiled = subprocess.run([*command, "--target", *targets, *keep_going], check=False)
    failed = set()

    if compiled.returncode:
        for target in targets:
            rebuilt = subprocess.run([*command, "--target", target], check=False)

            if rebuilt.returncode:
                failed.add(target)

    tests = json.loads(subprocess.check_output([*ctest, "--show-only=json-v1"], text=True))["tests"]

    if failed:
        excluded = unbuilt_tests(tests, executables, failed)
        print("Skipping CTest campaigns for unbuilt targets:", ", ".join(sorted(excluded)), flush=True)
        ctest += ["-E", test_pattern(excluded)]

    reports = Path(tempfile.mkdtemp(prefix="rigorous-report-", dir=build))
    reporting = destination and not compiled.returncode
    check = [sys.executable, Path(__file__).with_name("check-oracles.py"), build, "--config", "Release", "--coremath"]

    if args.quick:
        check += ["--only", *quick_tests]
        ctest += ["-R", test_pattern(quick_tests)]
    else:
        check.append("--extended")

    if failed:
        check += ["--failed-targets", *sorted(failed)]

    if cross_libm:
        check.append("--cross-libm")

    if reporting and not args.quick:
        check += ["--failure-report", reports / "extended.json"]

    inventory = subprocess.run(check, check=False)
    expected = {test["name"]: test for test in tests if not args.quick or test["name"] in quick_tests}
    ctest += ["--output-junit", reports / "ctest.xml"]
    environment = os.environ.copy()

    if reporting:
        trace_filename = reports.name + ".log"
        environment.update(GTEST_OUTPUT=f"xml:{reports}{os.sep}", CCMATH_ORACLE_FAILURE_FILE=trace_filename)
        ctest += ["--test-output-size-failed", "8388608"]

    suite = subprocess.run(ctest, check=False, env=environment)
    compiled.check_returncode()

    cases = completed_cases(reports / "ctest.xml", expected, suite.returncode)

    if reporting:
        report_failures(destination, reports, suite.returncode, inventory.returncode, expected, cases, trace_filename)

    inventory.check_returncode()
    suite.check_returncode()


if __name__ == "__main__":
    main()

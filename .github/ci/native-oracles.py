import argparse
import json
import os
from pathlib import Path
import platform
import shlex
import subprocess
import sys

from native_cmake import request_codemodel, test_executables, test_pattern, unbuilt_tests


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
    for macro in ("__FMA__", "CCMATH_TARGET_CPU_HAS_FMA"):
        if (macro in definitions) != enabled:
            raise ValueError(f"The pow oracle's {macro} does not match FMA={enabled}")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("mode", choices=["default", "no-builtin", "force-fma", "no-fma"])
    parser.add_argument("--quick", action="store_true")
    parser.add_argument("--build-dir", type=Path, default=Path("build-rigorous"))
    parser.add_argument("--coremath-root", type=Path, default=Path("coremath-prefix"))
    args = parser.parse_args()
    build = args.build_dir.resolve()
    request_codemodel(build)
    windows = platform.system() == "Windows"
    cross_libm = args.mode == "default" and not args.quick
    configure = ["cmake", "-S", ".", "-B", build]
    if windows:
        configure += [
            "-G", "Visual Studio 17 2022", "-A", "x64",
            f"-DCMAKE_TOOLCHAIN_FILE={Path(os.environ['VCPKG_ROOT']) / 'scripts/buildsystems/vcpkg.cmake'}",
            f"-DVCPKG_MANIFEST_DIR={Path('cmake/vcpkg').resolve()}",
            "-DCCMATH_ENABLE_COREMATH_TESTS=OFF",
        ]
    else:
        configure += ["-G", "Ninja", "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON",
                      "-DCCMATH_ENABLE_COREMATH_TESTS=ON",
                      f"-DCCMATH_COREMATH_ROOT={args.coremath_root.resolve()}"]

    configure += [
        "-DCMAKE_BUILD_TYPE=Release", "-DCMAKE_CXX_STANDARD=20", "-DCMAKE_CXX_STANDARD_REQUIRED=ON",
        "-DCCMATH_DESIRED_CXX_STANDARD=cxx_std_20", "-DCCMATH_BUILD_EXAMPLES=OFF",
        "-DCCMATH_BUILD_TESTS=ON", "-DCCMATH_BUILD_SIMPLE_TESTS=OFF", "-DCCMATH_BUILD_RIGOROUS_TESTS=ON",
        "-DCCMATH_ENABLE_MPFR_TESTS=ON", "-DCCMATH_ENABLE_SEARCH_TOOLS=ON",
        f"-DCCMATH_ENABLE_CROSS_LIBM_TESTS={'ON' if cross_libm else 'OFF'}",
        f"-DCCMATH_TEST_DISABLE_RUNTIME_BUILTIN={'OFF' if args.mode == 'default' else 'ON'}",
        f"-DCCMATH_TEST_FORCE_FMA={'ON' if args.mode == 'force-fma' else 'OFF'}",
        f"-DCCMATH_TEST_DISABLE_FMA={'ON' if args.mode == 'no-fma' else 'OFF'}",
        "-DCCMATH_ENABLE_AGGRESSIVE_WARNINGS=ON", "-DCCMATH_ENABLE_WARNINGS_AS_ERRORS=ON",
        f"-DCCMATH_ORACLE_LOG_ROOT={build / 'oracle-logs'}",
    ]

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
    compiled = subprocess.run([*command, "--target", *targets, *keep_going])
    failed = set()
    if compiled.returncode:
        for target in targets:
            rebuilt = subprocess.run([*command, "--target", target])
            if rebuilt.returncode:
                failed.add(target)

    if args.quick or failed:
        tests = json.loads(subprocess.check_output([*ctest, "--show-only=json-v1"], text=True))["tests"]
    if failed:
        excluded = unbuilt_tests(tests, executables, failed)
        print("Skipping CTest campaigns for unbuilt targets:", ", ".join(sorted(excluded)), flush=True)
        ctest += ["-E", test_pattern(excluded)]

    if args.quick:
        registered = {test["name"] for test in tests}
        if missing := set(quick_tests) - registered:
            raise ValueError(f"Quick campaigns missing from CTest: {sorted(missing)}")

        suite = subprocess.run([*ctest, "-R", test_pattern(quick_tests)])
        compiled.check_returncode()
        suite.check_returncode()
        return

    check = [sys.executable, ".github/ci/check-oracles.py", build, "--config", "Release", "--extended"]
    if failed:
        check += ["--failed-targets", *sorted(failed)]
    if not windows:
        check.append("--coremath")

    if cross_libm:
        check.append("--cross-libm")

    if args.mode != "default":
        check.append("--no-builtin")

    inventory = subprocess.run(check)
    suite = subprocess.run(ctest)
    compiled.check_returncode()
    inventory.check_returncode()
    suite.check_returncode()


if __name__ == "__main__":
    main()

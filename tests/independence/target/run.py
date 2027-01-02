#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

"""Check CMake target selection in an embedded build and an installed consumer."""
import argparse
import os
import subprocess
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent


def run(*args):
    print(subprocess.list2cmdline(args), flush=True)
    subprocess.run(args, check=True)


def check(work, args):
    package, installed = work / "build", work / "prefix"
    options = ["-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release",
               "-DCMAKE_TRY_COMPILE_CONFIGURATION=Release"]

    if args.cxx:
        options.append("-DCMAKE_CXX_COMPILER=" + args.cxx)

    run("cmake", "-S", HERE.parents[2], "-B", package, *options)
    run("cmake", "--install", package, "--prefix", installed)

    for target, flags in (("DEFAULT", []), ("CALLER_AVX2", []),
                          ("INVALID", ["-DCCMATH_SIMD_PREFER=INVALID"]),
                          ("AVX2", ["-DCCMATH_SIMD_PREFER=AVX2"]),
                          ("SSE2", ["-DCCMATH_SIMD_PREFER=SSE2"]),
                          ("RUNTIME", ["-DCCMATH_ENABLE_RUNTIME_CPU_DETECTION=ON", "-DCCMATH_SIMD_PREFER=AVX2"])):
        expected = "DEFAULT" if target == "INVALID" else target
        for kind, package_flags in (("local", []), ("installed", [f"-DCCMATH_PACKAGE_PREFIX={installed}"])):
            build = work / f"{target}-{kind}"
            run("cmake", "-S", HERE, "-B", build, *options, *package_flags,
                f"-DCCMATH_EXPECT_TARGET={expected}", *flags)
            run("cmake", "--build", build)

            if target not in ("AVX2", "CALLER_AVX2") or args.run_avx2:
                binary = build / ("cpu-target.exe" if os.name == "nt" else "cpu-target")

                if args.runner:
                    run(args.runner, binary)
                else:
                    run(binary)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cxx", default=os.getenv("CXX"))
    parser.add_argument("--runner", help="executable for running a cross-compiled target")
    parser.add_argument("--run-avx2", action="store_true", help="also execute on a known AVX2 host")

    with tempfile.TemporaryDirectory(prefix="ccmath-target-") as temp:
        check(Path(temp), parser.parse_args())

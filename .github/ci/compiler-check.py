import argparse
import os
from pathlib import Path
import shlex
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[2]
FLOOR = ROOT / ".github/ci/builtin_bit_cast_floor.cpp"
CONSUMER = ROOT / ".github/ci/quality-consumer/main.cpp"
RUNTIME = ROOT / ".github/ci/compiler-runtime.cpp"
COMPILERS = {
    "gcc": "eGCC",
    "clang": "eClang",
    "apple": "eAppleClang",
    "msvc": "eMSVC",
    "aocc": "eAmdAOCC",
    "icx": "eIntel",
    "nvhpc": "eNvidiaHPC",
    "edg-gnu": "eEDG",
    "edg-default": "eEDG",
}


def version_condition(family, version):
    major, minor, *patch = map(int, version.split("."))
    micro = patch[0] if patch else 0

    if family == "gcc":
        return (f"!defined(__clang__) && !defined(__EDG__) && __GNUC__ == {major} && "
                f"__GNUC_MINOR__ == {minor} && __GNUC_PATCHLEVEL__ == {micro}")

    if family in ("clang", "apple"):
        vendor = "defined(__apple_build_version__)" if family == "apple" else "!defined(__apple_build_version__)"

        return (f"defined(__clang__) && {vendor} && !defined(__INTEL_LLVM_COMPILER) && "
                f"__clang_major__ == {major} && __clang_minor__ == {minor} && __clang_patchlevel__ == {micro}")

    if family == "aocc":
        return "defined(__clang__) && !defined(__apple_build_version__)"

    if family == "msvc":
        compiler = major * 100 + minor
        build = f" && _MSC_FULL_VER == {compiler * 100000 + micro}" if patch else ""

        return f"defined(_M_X64) && !defined(__clang__) && _MSC_VER == {compiler}{build}"

    if family == "icx":
        if version == "2021.1.2":
            return "__INTEL_LLVM_COMPILER == 202110"

        return f"__INTEL_LLVM_COMPILER == {major * 10000 + minor * 100 + micro}"

    if family == "nvhpc":
        return f"__NVCOMPILER_MAJOR__ == {major} && __NVCOMPILER_MINOR__ == {minor}"

    mode = "__GNUC__ == 13" if family == "edg-gnu" else "!defined(__GNUC__)"

    return f"__EDG_VERSION__ == {major * 100 + minor} && {mode}"


def run(command, **kwargs):
    print(shlex.join(list(map(str, command))), flush=True)

    return subprocess.run(command, check=True, **kwargs)


def edg_default_supports_bit_cast(compiler, version, flags, work):
    witness = work / "edg-bit-cast.cpp"
    witness.write_text("static_assert(__builtin_bit_cast(unsigned, 1.0f) == 0x3f800000u);\n")

    try:
        run([compiler, *flags, "--no_code_gen", str(witness)], cwd=work,
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)

        return True
    except subprocess.CalledProcessError as error:
        print(error.stdout, flush=True)
        diagnostics = sorted(line.partition(": error: ")[2] for line in error.stdout.splitlines() if ": error: " in line)

        if (version not in ("6.5", "7.0") or error.returncode != 2
                or diagnostics != ['identifier "__builtin_bit_cast" is undefined', "type name is not allowed"]):
            raise

    message = f"Unsupported: EDG {version} default mode lacks __builtin_bit_cast in C++17. The CCMath floor is unqualified."
    print(f"::notice::{message}", flush=True)

    if summary := os.environ.get("GITHUB_STEP_SUMMARY"):
        with open(summary, "a", encoding="utf-8") as output:
            print(message, file=output)

    return False


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("family", choices=COMPILERS)
    parser.add_argument("version")
    parser.add_argument("compiler")
    parser.add_argument("--run-consumer", action="store_true")
    args = parser.parse_args()
    msvc = args.family == "msvc"
    edg = args.family.startswith("edg-")
    standard = "_MSVC_LANG" if msvc else "__cplusplus"
    flags = ["/nologo", "/std:c++17", "/EHsc", "/GR-", "/permissive-", "/Zc:__cplusplus", "/I" + str(ROOT / "include")] if msvc else [
        "--c++17" if edg else "-std=c++17", "-I" + str(ROOT / "include")
    ]

    if args.family in ("gcc", "clang", "apple"):
        flags.append("-fno-rtti")

    flags.extend(shlex.split(os.environ.get("COMPILER_FLAGS", "")))

    if not msvc:
        try:
            banner = run([args.compiler, "--version"], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True).stdout
        except subprocess.CalledProcessError as error:
            raise SystemExit(f"{args.compiler} --version exited {error.returncode}: {error.stdout}") from error

        print(banner, flush=True)

        if args.family == "aocc" and ("AOCC" not in banner.upper() or args.version not in banner):
            raise SystemExit(f"Expected an AMD AOCC {args.version} banner")

        if args.family == "icx" and args.version not in banner.split():
            raise SystemExit(f"Expected an Intel compiler {args.version} banner")

    with tempfile.TemporaryDirectory() as scratch:
        work = Path(scratch)
        identity = work / "identity.cpp"
        checks = (
            f"#if !({version_condition(args.family, args.version)})\n#error unexpected compiler identity or version\n#endif\n"
            f"static_assert({standard} == 201703L);\n"
        )

        if args.family == "edg-default":
            checks += (
                '#include "ccmath/__internal/config/compiler/edg.hpp"\n'
                "static_assert(CCMATH_COMPILER_EDG_VER == __EDG_VERSION__);\n"
                "#include <initializer_list>\n"
                "constexpr auto count(std::initializer_list<int> xs) { if constexpr (sizeof(int) >= 2) return xs.size(); }\n"
                "static_assert(count({1, 2, 3}) == 3);\n"
            )
        else:
            checks += (
                '#include "ccmath/__internal/config/compiler.hpp"\n'
                "using namespace ccm::_internal::platform;\n"
                f"static_assert(native_compiler<compiler::{COMPILERS[args.family]}>::value);\n"
            )

        identity.write_text(checks)

        def compile_only(src):
            if msvc:
                command = [args.compiler, *flags, "/c", str(src), "/Fo" + str(work / (src.stem + ".obj"))]
            elif edg:
                command = [args.compiler, *flags, "--no_code_gen", str(src)]
            else:
                command = [args.compiler, *flags, "-c", str(src), "-o", str(work / (src.stem + ".o"))]

            run(command, cwd=work)

        compile_only(identity)

        if args.family == "edg-default" and not edg_default_supports_bit_cast(args.compiler, args.version, flags, work):
            return

        cases = [(FLOOR, None)]

        if args.run_consumer:
            cases.append((CONSUMER, None if edg else ""))

            if not edg:
                cases.append((RUNTIME, "3 4 134217729 134217727 -18014398509481984\n"))

        failures = []

        for source, inputs in cases:
            try:
                if inputs is None:
                    compile_only(source)
                else:
                    program = work / (source.stem + (".exe" if msvc else ""))
                    output = ["/Fe" + str(program)] if msvc else ["-o", str(program)]
                    run([args.compiler, *flags, str(source), *output], cwd=work)
                    run([program], cwd=work, input=inputs, text=True)
            except subprocess.CalledProcessError as error:
                failures.append(f"{source.name} (exit {error.returncode})")

        if failures:
            raise SystemExit("Failed compiler checks: " + ", ".join(failures))


if __name__ == "__main__":
    main()

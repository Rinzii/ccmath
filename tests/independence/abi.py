# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

from functools import lru_cache, partial
import os
from pathlib import Path
import sys
import tempfile

from check import HEADERS, PROBE, run, test_source

CXX = os.environ.get("CXX", "cl" if os.name == "nt" else "c++")
VARIANT = test_source("abi_variant.hpp")
ABI = test_source("abi.cpp")
ABI_V1 = test_source("abi_v1.symbols")
X86_64 = ("x86_64", "amd64")


def baseline(machine, darwin):
    if machine in X86_64:
        return ("-march=x86-64",), "cfg_p64_sse2"

    if machine in ("aarch64", "arm64"):
        return ("-march=armv8-a",), "cfg_p53_armfma_neon" if darwin else "cfg_p113_armfma_neon"

    return (), None


def check_v1(exported, scope, profile):
    expected = set(ABI_V1.read_text(encoding="utf-8").splitlines())
    actual = {name.replace(scope, "ccm::") for name in exported}

    if profile == "extensions":
        expected.add("unsigned int ccm::abs<unsigned int, void>(unsigned int)")

    missing = expected - actual

    if missing:
        raise ValueError(f"{profile} lost ABI 1 symbols:\n" + "\n".join(sorted(missing)))

    if profile == "current" and actual - expected:
        raise ValueError(f"Review new symbols for {ABI_V1.name}:\n" + "\n".join(sorted(actual - expected)))


@lru_cache(maxsize=1)
def symbol_reader():
    if "NM" in os.environ:
        return os.environ["NM"]

    for name in ("llvm-nm", "nm"):
        tool = Path(run([CXX, "-print-prog-name=" + name], HEADERS).strip())

        if tool.is_absolute() and tool.is_file():
            return tool

    return "nm"


def symbols(library, *, raw=False, public=True):
    if library.suffix == ".dylib":
        flags = ["-gU" if public else "-U"]
    else:
        flags = ["-D", "--defined-only"] if public else ["--defined-only"]

    mode = [] if raw else ["-C"]
    marker = "3ccm" if raw else "ccm::"
    output = run([symbol_reader(), *mode, *flags, library], library.parent)

    return {line.split(maxsplit=2)[2] for line in output.splitlines() if marker in line}


def probe(directory, machine, darwin, name, *flags, abi=1, suffix="", standard=17):
    target, config = baseline(machine, darwin)
    library = directory / (name + (".dylib" if darwin else ".so"))
    command = [CXX, f"-std=c++{standard}", "-O0", "-fPIC", "-dynamiclib" if darwin else "-shared",
               "-I", HEADERS, "-include", VARIANT, *target, "-fmath-errno", *flags, ABI, PROBE, "-o", library]
    run(command, directory)
    linkage = symbols(library, raw=True)
    exported = symbols(library)
    scope = f"ccm::abi_v{abi}::"

    if len(linkage) != len(exported):
        raise ValueError(f"{name} demangled {len(exported)} of {len(linkage)} CCMath symbols")

    for symbol in sorted(linkage):
        if "_internal" in symbol:
            raise ValueError(f"{name} exposed a private name in {symbol}")

    if config:
        scope += f"{config}{suffix}::"

    if not any("::sqrt<double" in symbol for symbol in exported):
        raise ValueError(f"{name} exported no double square root")

    for symbol in sorted(exported):
        if scope not in symbol:
            raise ValueError(f"{name} exported {symbol}")

    if abi == 1 and config:
        check_v1(exported, scope, name)

    return library, linkage


def private_symbols(library):
    private = {symbol for symbol in symbols(library, raw=True, public=False) if "_internal" in symbol}

    if not private:
        raise ValueError(f"No private symbols in {library}")

    return private


def check_coff(directory):
    linker = "link.exe" if os.name == "nt" else "lld-link"

    def compile_object(name, *flags):
        obj = name + ".obj"
        run([CXX, "/nologo", "/std:c++17", "/WX", "/I" + str(HEADERS), "/FI" + str(VARIANT), *flags,
             "/c", "/Tp" + str(ABI), "/Fo" + obj], directory)

        return obj

    current = compile_object("current")
    link = [linker, "/nologo", "/dll", "/noentry", "/nodefaultlib", "/out:abi.dll"]

    def expect_mismatch(obj, key):
        try:
            run([*link, current, obj], directory)
        except RuntimeError as error:
            if f"CCMath.{key}" not in str(error):
                raise
        else:
            raise ValueError(f"Linker accepted mismatched CCMath {key} for {obj}")

    run([*link, current, compile_object("patch", "/DCCM_TEST_OTHER_RELEASE")], directory)

    if Path(CXX).stem.lower() == "cl":
        flags = ["/DCCM_CONFIG_FREESTANDING", "/DCCM_CONFIG_ASSUME_ROUND_NEAREST_ONLY"]
        traditional = compile_object("traditional", "/Zc:preprocessor-", *flags)
        conforming = compile_object("conforming", "/Zc:preprocessor", *flags)
        run([*link, traditional, conforming], directory)
        expect_mismatch(traditional, "configuration")
        expect_mismatch(conforming, "configuration")

    for name, option, key in (("revision", "/DCCM_TEST_ABI_VERSION=2", "ABI"),
                              ("noerrno", "/DCCM_CONFIG_DISABLE_ERRNO", "configuration"),
                              ("upward", "/DCCM_CONSTEXPR_ROUNDING_MODE=FE_UPWARD", "configuration"),
                              ("fast", "/fp:fast", "configuration")):
        expect_mismatch(compile_object(name, option), key)

    print("Linked a patch release and rejected incompatible ABI and configuration")


def check_translation_units(directory):
    header = test_source("header.cpp", "abi")
    compile_cpp = [CXX, "-std=c++17", "-I", HEADERS, "-c"]
    run([*compile_cpp, test_source("v1_test.cpp", "abi"), "-o", "consumer.o"], directory)
    run([*compile_cpp, header, "-o", "header.o"], directory)
    run([CXX, "consumer.o", "header.o", "-o", "matching"], directory)
    run([directory / "matching"], directory)

    for option in ("CCM_CONFIG_DISABLE_ERRNO", "CCM_CONSTEXPR_ROUNDING_MODE=FE_UPWARD"):
        run([*compile_cpp, "-D" + option, header, "-o", "variant.o"], directory)

        try:
            run([CXX, "consumer.o", "variant.o", "-o", "mismatched"], directory)
        except RuntimeError as error:
            if "rounds_up" not in str(error):
                raise
        else:
            raise ValueError(f"Linker accepted rounds_up with inconsistent {option}")


def check(directory):
    check_translation_units(directory)

    target = run([CXX, "-dumpmachine"], directory).strip().lower()
    machine = target.partition("-")[0]
    build = partial(probe, directory, machine, "darwin" in target)
    library, current = build("current")
    other, patch = build("patch", "-DCCM_TEST_OTHER_RELEASE")

    if current != patch:
        raise ValueError(f"Release number changed the public ABI: {min(current ^ patch)}")

    _, modern = build("cxx20", standard=20)

    if current - modern:
        raise ValueError(f"C++20 lost a C++17 header symbol: {min(current - modern)}")

    shared = private_symbols(library) & private_symbols(other)

    if shared:
        raise ValueError(f"Releases share a private symbol: {min(shared)}")

    variants = [
        build("revision", "-DCCM_TEST_ABI_VERSION=2", abi=2),
        build("noerrno", "-DCCM_CONFIG_DISABLE_ERRNO", suffix="_noerrno"),
        build("extensions", "-DCCM_CONFIG_NONSTANDARD_EXTENSIONS", suffix="_extensions"),
        build("finite", "-ffinite-math-only", suffix="_finite"),
        build("nomatherrno", "-fno-math-errno", suffix="_nomatherrno"),
        build("fast", "-ffast-math", suffix="_fast_finite_nomatherrno"),
    ]

    if machine in X86_64:
        variants.append(build("avx2", "-mavx2", suffix="_sse41_sse42_avx_avx2"))

    seen = current.copy()

    for _, variant in variants:
        common = seen & variant

        if common:
            raise ValueError(f"Incompatible builds share {min(common)}")

        seen.update(variant)

    print(f"Checked {len(current)} public symbols across releases and {len(variants)} incompatible builds")


if __name__ == "__main__":
    try:
        with tempfile.TemporaryDirectory() as directory:
            if Path(CXX).stem.lower() in ("cl", "clang-cl"):
                check_coff(Path(directory))
            else:
                check(Path(directory))
    except (OSError, RuntimeError, ValueError) as error:
        sys.exit(str(error))

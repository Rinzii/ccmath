import json
import os
import subprocess

from check import HEADERS, ROOT

CXX = os.environ.get("CXX", "c++")
OPTIONS = json.loads((ROOT / "packaging/library.json").read_text())["options"]
HEADER = "#include <ccmath/__internal/config/abi.hpp>\n"
ABI_V1 = {
    "DETERMINISTIC": "det",
    "ENABLE_RUNTIME_CPU_DETECTION": "dispatch",
    "NONSTANDARD_EXTENSIONS": "extensions",
    "FREESTANDING": "free",
    "ASSUME_ROUND_NEAREST_ONLY": "nearest",
    "DISABLE_INLINE_ASM": "noasm",
    "DISABLE_ERRNO": "noerrno",
    "DISABLE_FENV": "nofenv",
    "DISABLE_RUNTIME_BUILTIN_FMA": "nofma",
    "DISABLE_RUNTIME_SIMD": "nosimd",
    "EXIT_ON_ROUNDING_FAILURE": "strict",
    "DISABLE_PERMISSIVE_ERRNO_CONSTANTS": "stricterrno",
    "DISABLE_REDUCED_PRECISION_POWL": "widepow",
}


def compile_source(source, *flags, diagnostic=None):
    command = [CXX, "-std=c++17", "-I", HEADERS, "-x", "c++", *flags]
    run = subprocess.run([*command, "-"], input=source, text=True, capture_output=True)

    if diagnostic:
        if not run.returncode or diagnostic not in run.stderr:
            raise ValueError(f"Expected {diagnostic} with {flags}: {run.stderr}")

        return

    if run.returncode:
        raise ValueError(f"{flags}: {run.stderr}")

    return run.stdout


def probe(*flags, header=HEADER):
    output = compile_source(header + "CCMATH_CONFIG_NAMESPACE\n", "-E", "-P", *flags)
    return output.strip().splitlines()[-1]


def reject(*flags, diagnostic):
    compile_source(HEADER, "-fsyntax-only", *flags, diagnostic=diagnostic)


def expect(expected, *flags):
    actual = probe(*flags)

    if expected != actual:
        raise ValueError(f"{flags}: expected {expected}, got {actual}")


def check_options():
    base = probe()
    enabled = ["-DCCMATH_CONFIGURED"]
    for name, option in OPTIONS.items():
        macro = option.get("macro", name.upper())
        setting = "-DCCM_CONFIG_" + macro
        target = "-DCCMATH_TARGET_" + macro
        diagnostic = f"CCM_CONFIG_{macro} conflicts with the CCMath target"
        reject("-DCCMATH_CONFIGURED", setting, diagnostic=diagnostic)
        reject("-DCCMATH_CONFIGURED", target, diagnostic=diagnostic)
        tag = ABI_V1.get(macro, option["abi"])
        suffix = "_" + tag if tag else ""
        expect(base + suffix, "-DCCMATH_CONFIGURED", setting + "=0", target)

        if macro in ABI_V1:
            enabled.extend((setting, target))

    expect(base + "_" + "_".join(ABI_V1.values()), *enabled)
    expect(base + "_free", "-ffreestanding", "-nostdinc", "-nostdinc++")
    expect(base, "-ffreestanding", "-DCCM_CONFIG_HOSTED")

    direct = "#include <ccmath/__internal/config/configuration.hpp>\n"
    if probe("-ffreestanding", header=direct + HEADER) != base + "_free":
        raise ValueError("Configuration included first lost freestanding detection")

    pin = "-DCCMATH_EXPECTED_CONFIG_NAMESPACE=" + base
    compile_source(HEADER, "-fsyntax-only", pin)
    reject(pin, "-DCCM_CONFIG_DISABLE_ERRNO", diagnostic="CCMath configuration mismatch")
    reject(pin + "_noerrno", diagnostic="CCMath configuration mismatch")
    reject("-DCCM_CONFIG_DETERMINISTIC", "-D_det=_dispatch", diagnostic="conflicts with the CCMath ABI tag")
    expect(base + "_noerrno_nofenv", "-DCCM_CONFIG_DISABLE_ERRNO", "-DCCM_CONFIG_DISABLE_FENV", "-D_noerrno_nofenv=")


def check_targets():
    clean = ["-undef", "-D__STDC_HOSTED__=1"]
    expect("cfg", *clean)
    expect("cfg_p53_sse2", *clean, "-D_MSC_VER=1930", "-D_M_X64")
    expect("cfg_p53_sse2", *clean, "-D_MSC_VER=1930", "-D_M_X64", "-Dcfg_p53=cfg_p113")
    expect("cfg_p64_sse2", *clean, "-D__LDBL_MANT_DIG__=64", "-D__SSE2__", "-Dcfg_p64=cfg_p113")
    reject(*clean, "-D__LDBL_MANT_DIG__=64", "-Dcfg_p=other", diagnostic="cfg_p conflicts with the CCMath ABI")
    reject(*clean, "-Dcfg=other", diagnostic="cfg conflicts with the CCMath ABI")
    expect("cfg_p53_neon", *clean, "-D_MSC_VER=1930", "-D_M_ARM64")
    expect("cfg_p53", *clean, "-D_MSC_VER=1930", "-D_M_ARM64", "-D_M_ARM64EC")
    expect("cfg_p113_armfma_neon", *clean, "-D__LDBL_MANT_DIG__=113", "-D__ARM_NEON", "-D__ARM_FEATURE_FMA")
    expect("cfg_p64_sse2_sse41_sse42_avx_avx2_fma_fma4_eval64_fast_finite_nomatherrno", *clean,
           "-D__LDBL_MANT_DIG__=64", "-D__SSE2__", "-D__SSE4_1__", "-D__SSE4_2__", "-D__AVX__",
           "-D__AVX2__", "-D__FMA__", "-D__FMA4__", "-D__FLT_EVAL_METHOD__=1", "-D__FAST_MATH__",
           "-D__FINITE_MATH_ONLY__=1", "-D__NO_MATH_ERRNO__")
    expect("cfg_evalext", *clean, "-D__FLT_EVAL_METHOD__=2")
    expect("cfg_evalext", *clean, "-D__FLT_EVAL_METHOD__=-1")

    for isa, flags in (("SSE2", []), ("SSE2", ["-D__SSE2__", "-D__AVX2__"]), ("AVX2", ["-D__SSE2__"])):
        reject(*clean, "-DCCMATH_CONFIGURED", "-DCCMATH_TARGET_" + isa, *flags,
               diagnostic=f"CCMath was configured for {isa}")

    for isa in ("AVX2", "FMA", "SSE2", "NEON"):
        native = "__ARM_NEON" if isa == "NEON" else "__" + isa + "__"

        if probe(*clean, "-D" + native) == probe(*clean, "-DCCM_CONFIG_RT_SIMD_HAS_" + isa):
            raise ValueError(f"Forced {isa} aliases the native target")


def check_overrides():
    profiles = ["CCM_CONFIG_FORCE_FENV_H", "CCM_CONFIG_NO_FORCED_INLINE", "CCM_MATH=CCM_MATH_FAST",
                "CCM_MATH=4", "CCM_MATH=8", "CCM_MATH=32"]
    names = {probe(), *(probe("-D" + option) for option in profiles)}

    if len(names) != len(profiles) + 1:
        raise ValueError(f"Colliding overrides: {names}")

    disabled = "-DCCM_CONFIG_DISABLE_FENV"
    modes = {"TONEAREST": "", "UPWARD": "_rup", "DOWNWARD": "_rdown", "TOWARDZERO": "_rzero"}
    base = probe()
    for flags in ([], [disabled]):
        reject(*flags, "-DCCM_CONSTEXPR_ROUNDING_MODE=FE_MISSPELLED", diagnostic="FE_MISSPELLED")

        for mode, tag in modes.items():
            expected = base + tag + ("_nofenv" if flags else "")
            expect(expected, *flags, "-DCCM_CONSTEXPR_ROUNDING_MODE=FE_" + mode)
            expect(expected, *flags, "-DCCM_CONSTEXPR_ROUNDING_MODE=CCM_FE_" + mode)

    rounding = "#include <ccmath/__internal/support/fenv/rounding_mode.hpp>\n"
    for mode in modes:
        flags = ["-E", "-P", disabled]
        original = compile_source(rounding, *flags, "-DCCM_CONSTEXPR_ROUNDING_MODE=FE_" + mode)
        alias = compile_source(rounding, *flags, "-DCCM_CONSTEXPR_ROUNDING_MODE=CCM_FE_" + mode)

        if original != alias:
            raise ValueError(f"Rounding aliases produce different definitions for {mode}")

    expect(probe(disabled, "-DCCM_CONSTEXPR_ROUNDING_MODE=FE_UPWARD"), disabled,
           "-DCCM_CONSTEXPR_ROUNDING_MODE=2048", "-Werror", "-Wundef")
    reject(disabled, "-DCCM_CONSTEXPR_ROUNDING_MODE=123", diagnostic="Unsupported CCM_CONSTEXPR_ROUNDING_MODE")

    source = "constexpr bool up = true;\n#define CCM_CONSTEXPR_ROUNDING_MODE (up ? FE_UPWARD : FE_DOWNWARD)\n"
    compile_source(source + HEADER, "-fsyntax-only", diagnostic="CCM_CONSTEXPR_ROUNDING_MODE must be")


if __name__ == "__main__":
    check_options()
    check_targets()
    check_overrides()

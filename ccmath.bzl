_OPTIONS = {
    "disable_runtime_simd": ("CCM_CONFIG_DISABLE_RUNTIME_SIMD", ""),
    "enable_runtime_cpu_detection": ("CCM_CONFIG_ENABLE_RUNTIME_CPU_DETECTION", ""),
    "disable_runtime_builtin_fma": ("CCM_CONFIG_DISABLE_RUNTIME_BUILTIN_FMA", "-ffp-contract=off"),
    "disable_inline_asm": ("CCM_CONFIG_DISABLE_INLINE_ASM", ""),
    "disable_errno": ("CCM_CONFIG_DISABLE_ERRNO", ""),
    "disable_permissive_errno_constants": ("CCM_CONFIG_DISABLE_PERMISSIVE_ERRNO_CONSTANTS", ""),
    "disable_fenv": ("CCM_CONFIG_DISABLE_FENV", ""),
    "assume_round_nearest_only": ("CCM_CONFIG_ASSUME_ROUND_NEAREST_ONLY", ""),
    "freestanding": ("CCM_CONFIG_FREESTANDING", ""),
    "disable_reduced_precision_powl": ("CCM_CONFIG_DISABLE_REDUCED_PRECISION_POWL", ""),
    "enable_nonstandard_extensions": ("CCM_CONFIG_NONSTANDARD_EXTENSIONS", ""),
    "exit_on_rounding_failure": ("CCM_CONFIG_EXIT_ON_ROUNDING_FAILURE", ""),
    "deterministic": ("CCM_CONFIG_DETERMINISTIC", "-ffp-contract=off"),
}

def _cxxopts_impl(ctx):
    options = list(ctx.attr.flags)
    if ctx.attr.cpu and ctx.attr.avx2:
        options.append("/arch:AVX2" if ctx.attr.msvc else "-mavx2")
    elif ctx.attr.cpu == "x86_32":
        options.append("/arch:SSE2" if ctx.attr.msvc else "-msse2")
    if ctx.attr.cpu == "x86_32" and not ctx.attr.msvc:
        options.append("-mfpmath=sse")
    flags = " ".join(options)
    if flags:
        print("Warning: CCMath adds %s to C++ targets using the ccmath wrapper." % flags)
    return [platform_common.TemplateVariableInfo({"CCMATH_CXXOPTS": flags})]

_cxxopts = rule(
    implementation = _cxxopts_impl,
    attrs = {
        "flags": attr.string_list(),
        "avx2": attr.bool(),
        "cpu": attr.string(),
        "msvc": attr.bool(),
    },
)

def declare_ccmath_options():
    defines = []
    flags = []
    for option, (macro, flag) in _OPTIONS.items():
        enabled = {"ccmath_" + option: "true"}
        native.config_setting(
            name = option,
            define_values = enabled,
            visibility = ["//visibility:public"] if flag else ["//visibility:private"],
        )

        if flag:
            native.config_setting(
                name = option + "_msvc",
                define_values = enabled,
                flag_values = {"@rules_cc//cc/compiler:compiler": "msvc-cl"},
                visibility = ["//visibility:public"],
            )
            native.config_setting(
                name = option + "_clang_cl",
                define_values = enabled,
                flag_values = {"@rules_cc//cc/compiler:compiler": "clang-cl"},
                visibility = ["//visibility:public"],
            )
            flags = flags + select({
                ":" + option + "_msvc": [],
                ":" + option + "_clang_cl": ["/clang:" + flag],
                ":" + option: [flag],
                "//conditions:default": [],
            })

        defines = defines + select({
            ":" + option: [macro],
            "//conditions:default": [],
        })

    native.config_setting(name = "prefer_sse2", define_values = {"ccmath_simd_prefer": "sse2"})
    for compiler in ("msvc-cl", "clang-cl"):
        native.config_setting(
            name = "arch_" + compiler,
            flag_values = {"@rules_cc//cc/compiler:compiler": compiler},
        )
    _cxxopts(
        name = "ccmath_cxxopts",
        flags = flags,
        avx2 = select({
            ":prefer_sse2": False,
            ":deterministic": False,
            ":freestanding": False,
            ":enable_runtime_cpu_detection": False,
            "//conditions:default": True,
        }),
        cpu = select({
            "@platforms//cpu:x86_64": "x86_64",
            "@platforms//cpu:x86_32": "x86_32",
            "//conditions:default": "",
        }),
        msvc = select({
            ":arch_msvc-cl": True,
            ":arch_clang-cl": True,
            "//conditions:default": False,
        }),
        visibility = ["//visibility:public"],
    )
    return defines

def ccmath(rule, *, name, deps = [], cxxopts = [], toolchains = [], **kwargs):
    rule(
        name = name,
        deps = deps + [Label("//:ccmath")],
        cxxopts = cxxopts + ["$(CCMATH_CXXOPTS)"],
        toolchains = toolchains + [Label("//:ccmath_cxxopts")],
        **kwargs
    )

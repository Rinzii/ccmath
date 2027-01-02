_OPTIONS = {
    "disable_runtime_simd": ("DISABLE_RUNTIME_SIMD", ""),
    "enable_runtime_cpu_detection": ("ENABLE_RUNTIME_CPU_DETECTION", ""),
    "disable_runtime_builtin_fma": ("DISABLE_RUNTIME_BUILTIN_FMA", "-ffp-contract=off"),
    "disable_inline_asm": ("DISABLE_INLINE_ASM", ""),
    "disable_errno": ("DISABLE_ERRNO", ""),
    "disable_permissive_errno_constants": ("DISABLE_PERMISSIVE_ERRNO_CONSTANTS", ""),
    "disable_fenv": ("DISABLE_FENV", ""),
    "assume_round_nearest_only": ("ASSUME_ROUND_NEAREST_ONLY", ""),
    "freestanding": ("FREESTANDING", ""),
    "disable_reduced_precision_powl": ("DISABLE_REDUCED_PRECISION_POWL", ""),
    "enable_nonstandard_extensions": ("NONSTANDARD_EXTENSIONS", ""),
    "exit_on_rounding_failure": ("EXIT_ON_ROUNDING_FAILURE", ""),
    "deterministic": ("DETERMINISTIC", "-ffp-contract=off"),
}

def _cxxopts_impl(ctx):
    options = list(ctx.attr.flags)
    cpu = ctx.attr.cpu if ctx.attr.select_arch and (ctx.attr.avx2 or ctx.attr.sse2) else ""
    msvc = ctx.attr.compiler == "msvc"
    if cpu and not ctx.attr.sse2:
        options.append("/arch:AVX2" if msvc else "-mavx2")
    elif cpu == "x86_32":
        options.append("/arch:SSE2" if msvc else "-msse2")
    elif cpu == "x86_64" and not msvc:
        options.append("-march=x86-64")

    if cpu == "x86_32" and ctx.attr.compiler == "gcc":
        options.append("-mfpmath=sse")

    flags = " ".join(options)
    if flags:
        print("Warning: CCMath adds %s to C++ targets using the ccmath wrapper." % flags)
    return [platform_common.TemplateVariableInfo({"CCMATH_CXXOPTS": flags})]

_cxxopts = rule(
    implementation = _cxxopts_impl,
    attrs = {
        "flags": attr.string_list(),
        "select_arch": attr.bool(),
        "avx2": attr.bool(),
        "sse2": attr.bool(),
        "cpu": attr.string(),
        "compiler": attr.string(),
    },
)

def declare_ccmath_options():
    defines = ["CCMATH_CONFIGURED"]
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
            ":" + option: ["CCM_CONFIG_" + macro, "CCMATH_TARGET_" + macro],
            "//conditions:default": [],
        })

    native.config_setting(name = "prefer_avx2", define_values = {"ccmath_simd_prefer": "avx2"})
    native.config_setting(name = "prefer_sse2", define_values = {"ccmath_simd_prefer": "sse2"})
    _cxxopts(
        name = "ccmath_cxxopts",
        flags = flags,
        select_arch = select({
            ":deterministic": False,
            ":freestanding": False,
            "//conditions:default": True,
        }),
        avx2 = select({
            ":prefer_avx2": True,
            "//conditions:default": False,
        }),
        sse2 = select({
            ":prefer_sse2": True,
            ":enable_runtime_cpu_detection": True,
            "//conditions:default": False,
        }),
        cpu = select({
            "@platforms//cpu:x86_64": "x86_64",
            "@platforms//cpu:x86_32": "x86_32",
            "//conditions:default": "",
        }),
        compiler = select({
            "@rules_cc//cc/compiler:msvc-cl": "msvc",
            "@rules_cc//cc/compiler:clang-cl": "msvc",
            "@rules_cc//cc/compiler:gcc": "gcc",
            "@rules_cc//cc/compiler:mingw-gcc": "gcc",
            "//conditions:default": "",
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

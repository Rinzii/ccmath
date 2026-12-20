_OPTIONS = {
    "disable_runtime_simd": ("CCM_CONFIG_DISABLE_RUNTIME_SIMD", ""),
    "disable_inline_asm": ("CCM_CONFIG_DISABLE_INLINE_ASM", ""),
    "disable_errno": ("CCM_CONFIG_DISABLE_ERRNO", ""),
    "disable_permissive_errno_constants": ("CCM_CONFIG_DISABLE_PERMISSIVE_ERRNO_CONSTANTS", ""),
    "disable_fenv": ("CCM_CONFIG_DISABLE_FENV", ""),
    "assume_round_nearest_only": ("CCM_CONFIG_ASSUME_ROUND_NEAREST_ONLY", ""),
    "freestanding": ("CCM_CONFIG_FREESTANDING", ""),
    "disable_reduced_precision_powl": ("CCM_CONFIG_DISABLE_REDUCED_PRECISION_POWL", ""),
    "disable_system_math": ("CCM_CONFIG_DISABLE_SYSTEM_MATH", ""),
    "enable_nonstandard_extensions": ("CCM_CONFIG_NONSTANDARD_EXTENSIONS", ""),
    "exit_on_rounding_failure": ("CCM_CONFIG_EXIT_ON_ROUNDING_FAILURE", ""),
    "deterministic": ("CCM_CONFIG_DETERMINISTIC", "-ffp-contract=off"),
}

def _cxxopts_impl(ctx):
    flags = " ".join(ctx.attr.flags)
    if flags:
        print("Warning: CCMath adds %s to C++ targets using the ccmath wrapper." % flags)
    return [platform_common.TemplateVariableInfo({"CCMATH_CXXOPTS": flags})]

_cxxopts = rule(
    implementation = _cxxopts_impl,
    attrs = {"flags": attr.string_list()},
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
            flags = flags + select({
                ":" + option + "_msvc": [],
                ":" + option: [flag],
                "//conditions:default": [],
            })

        defines = defines + select({
            ":" + option: [macro],
            "//conditions:default": [],
        })

    _cxxopts(name = "ccmath_cxxopts", flags = flags, visibility = ["//visibility:public"])
    return defines

def ccmath(rule, *, name, deps = [], cxxopts = [], toolchains = [], **kwargs):
    rule(
        name = name,
        deps = deps + [Label("//:ccmath")],
        cxxopts = cxxopts + ["$(CCMATH_CXXOPTS)"],
        toolchains = toolchains + [Label("//:ccmath_cxxopts")],
        **kwargs
    )

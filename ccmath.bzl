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

def declare_ccmath_options():
    defines = []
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

        defines = defines + select({
            ":" + option: [macro],
            "//conditions:default": [],
        })

    return defines

def ccmath(rule, *, name, deps = [], cxxopts = [], **kwargs):
    for option, (_, flag) in _OPTIONS.items():
        if flag:
            cxxopts = cxxopts + select({
                Label("//:" + option + "_msvc"): [],
                Label("//:" + option): [flag],
                "//conditions:default": [],
            })

    rule(
        name = name,
        deps = deps + [Label("//:ccmath")],
        cxxopts = cxxopts,
        **kwargs
    )

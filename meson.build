project('ccmath', 'cpp',
  version: '0.4.0',
  meson_version: '>=1.0.0',
  default_options: ['cpp_std=c++17'],
)

ccmath_args = []
if not get_option('enable_runtime_simd')
    ccmath_args += '-DCCM_CONFIG_DISABLE_RUNTIME_SIMD'
endif
if get_option('disable_inline_asm')
    ccmath_args += '-DCCM_CONFIG_DISABLE_INLINE_ASM'
endif
if get_option('disable_errno')
    ccmath_args += '-DCCM_CONFIG_DISABLE_ERRNO'
endif
if get_option('disable_permissive_errno_constants')
    ccmath_args += '-DCCM_CONFIG_DISABLE_PERMISSIVE_ERRNO_CONSTANTS'
endif
if get_option('disable_fenv')
    ccmath_args += '-DCCM_CONFIG_DISABLE_FENV'
endif
if get_option('assume_round_nearest_only')
    ccmath_args += '-DCCM_CONFIG_ASSUME_ROUND_NEAREST_ONLY'
endif
if get_option('freestanding')
    ccmath_args += '-DCCM_CONFIG_FREESTANDING'
endif
if get_option('disable_reduced_precision_powl')
    ccmath_args += '-DCCM_CONFIG_DISABLE_REDUCED_PRECISION_POWL'
endif
if get_option('disable_system_math')
    ccmath_args += '-DCCM_CONFIG_DISABLE_SYSTEM_MATH'
endif
if get_option('enable_nonstandard_extensions')
    ccmath_args += '-DCCM_CONFIG_NONSTANDARD_EXTENSIONS'
endif
if get_option('exit_on_rounding_failure')
    ccmath_args += '-DCCM_CONFIG_EXIT_ON_ROUNDING_FAILURE'
endif
if get_option('deterministic')
    ccmath_args += '-DCCM_CONFIG_DETERMINISTIC'
    if meson.get_compiler('cpp').get_id() != 'msvc'
        warning('CCMath deterministic adds -ffp-contract=off to targets using CCMath.')
        ccmath_args += '-ffp-contract=off'
    endif
endif

ccmath_inc = include_directories('include')
ccmath_dep = declare_dependency(
    include_directories : ccmath_inc,
    compile_args : ccmath_args,
    version : meson.project_version(),
)
meson.override_dependency('ccmath', ccmath_dep)

project('ccmath', 'cpp',
  version: '0.4.0',
  meson_version: '>=1.0.0',
  default_options: ['cpp_std=c++17'],
)

ccmath_args = ['-DCCMATH_CONFIGURED']
if not get_option('enable_runtime_simd')
    ccmath_args += ['-DCCM_CONFIG_DISABLE_RUNTIME_SIMD', '-DCCMATH_TARGET_DISABLE_RUNTIME_SIMD']
endif
if get_option('enable_runtime_cpu_detection')
    ccmath_args += ['-DCCM_CONFIG_ENABLE_RUNTIME_CPU_DETECTION', '-DCCMATH_TARGET_ENABLE_RUNTIME_CPU_DETECTION']
endif
if get_option('disable_runtime_builtin_fma')
    ccmath_args += ['-DCCM_CONFIG_DISABLE_RUNTIME_BUILTIN_FMA', '-DCCMATH_TARGET_DISABLE_RUNTIME_BUILTIN_FMA']
    if meson.get_compiler('cpp').get_id() != 'msvc'
        warning('CCMath disable_runtime_builtin_fma adds -ffp-contract=off to targets using CCMath.')
        ccmath_args += meson.get_compiler('cpp').get_argument_syntax() == 'msvc' ? '/clang:-ffp-contract=off' : '-ffp-contract=off'
    endif
endif
if get_option('disable_inline_asm')
    ccmath_args += ['-DCCM_CONFIG_DISABLE_INLINE_ASM', '-DCCMATH_TARGET_DISABLE_INLINE_ASM']
endif
if get_option('disable_errno')
    ccmath_args += ['-DCCM_CONFIG_DISABLE_ERRNO', '-DCCMATH_TARGET_DISABLE_ERRNO']
endif
if get_option('disable_permissive_errno_constants')
    ccmath_args += ['-DCCM_CONFIG_DISABLE_PERMISSIVE_ERRNO_CONSTANTS', '-DCCMATH_TARGET_DISABLE_PERMISSIVE_ERRNO_CONSTANTS']
endif
if get_option('disable_fenv')
    ccmath_args += ['-DCCM_CONFIG_DISABLE_FENV', '-DCCMATH_TARGET_DISABLE_FENV']
endif
if get_option('assume_round_nearest_only')
    ccmath_args += ['-DCCM_CONFIG_ASSUME_ROUND_NEAREST_ONLY', '-DCCMATH_TARGET_ASSUME_ROUND_NEAREST_ONLY']
endif
if get_option('freestanding')
    ccmath_args += ['-DCCM_CONFIG_FREESTANDING', '-DCCMATH_TARGET_FREESTANDING']
endif
if get_option('disable_reduced_precision_powl')
    ccmath_args += ['-DCCM_CONFIG_DISABLE_REDUCED_PRECISION_POWL', '-DCCMATH_TARGET_DISABLE_REDUCED_PRECISION_POWL']
endif
if get_option('enable_nonstandard_extensions')
    ccmath_args += ['-DCCM_CONFIG_NONSTANDARD_EXTENSIONS', '-DCCMATH_TARGET_NONSTANDARD_EXTENSIONS']
endif
if get_option('exit_on_rounding_failure')
    ccmath_args += ['-DCCM_CONFIG_EXIT_ON_ROUNDING_FAILURE', '-DCCMATH_TARGET_EXIT_ON_ROUNDING_FAILURE']
endif
if get_option('deterministic')
    ccmath_args += ['-DCCM_CONFIG_DETERMINISTIC', '-DCCMATH_TARGET_DETERMINISTIC']
    if meson.get_compiler('cpp').get_id() != 'msvc'
        warning('CCMath deterministic adds -ffp-contract=off to targets using CCMath.')
        ccmath_args += meson.get_compiler('cpp').get_argument_syntax() == 'msvc' ? '/clang:-ffp-contract=off' : '-ffp-contract=off'
    endif
endif

preference = get_option('enable_runtime_cpu_detection') ? 'sse2' : get_option('simd_prefer')
if (preference != 'default' and host_machine.cpu_family() in ['x86', 'x86_64'] and
    not get_option('deterministic') and not get_option('freestanding'))
    compiler = meson.get_compiler('cpp')
    ms = compiler.get_argument_syntax() == 'msvc'
    avx2 = ms ? '/arch:AVX2' : '-mavx2'
    if preference == 'avx2' and compiler.has_argument(avx2)
        ccmath_args += [avx2, '-DCCMATH_TARGET_AVX2']
    else
        ccmath_args += '-DCCMATH_TARGET_SSE2'
        if host_machine.cpu_family() == 'x86'
            ccmath_args += ms ? '/arch:SSE2' : '-msse2'
        elif not ms
            ccmath_args += '-march=x86-64'
        endif
    endif

    if host_machine.cpu_family() == 'x86' and compiler.get_id() == 'gcc'
        ccmath_args += '-mfpmath=sse'
    endif
endif

ccmath_inc = include_directories('include')
ccmath_dep = declare_dependency(
    include_directories : ccmath_inc,
    compile_args : ccmath_args,
    version : meson.project_version(),
)
meson.override_dependency('ccmath', ccmath_dep)

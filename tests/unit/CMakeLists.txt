ccmath_add_suite(simple abi OWN_MAIN SOURCES ../src/abi/v1_test.cpp ../src/abi/header.cpp)
ccmath_add_suite(simple basic DIRECTORY ../src/math/basic
        EXCLUDE abs_nonstandard_extensions_config_test.cpp fdim_constexpr_rounding_config_test.cpp fma_constexpr_upward_config_test.cpp)
ccmath_add_suite(simple compare DIRECTORY ../src/math/compare)
ccmath_add_suite(simple exponential DIRECTORY ../src/math/expo
        EXCLUDE expm1_constexpr_rounding_config_test.cpp logaddexp_constexpr_rounding_config_test.cpp)
ccmath_add_suite(simple fmanip DIRECTORY ../src/math/fmanip)
ccmath_add_suite(simple misc DIRECTORY ../src/math/misc)
ccmath_add_suite(simple nearest DIRECTORY ../src/math/nearest)
ccmath_add_suite(simple power DIRECTORY ../src/math/power
        EXCLUDE pow_constexpr_rounding_config_test.cpp sqrt_constexpr_rounding_config_test.cpp)
ccmath_add_suite(simple hyperbolic DIRECTORY ../src/math/hyper)
ccmath_add_suite(simple trigonometric DIRECTORY ../src/math/trig EXCLUDE tan_constexpr_rounding_config_test.cpp)
ccmath_add_suite(simple ext DIRECTORY ../src/ext EXCLUDE constexpr_smoke_test.cpp)
ccmath_add_suite(simple internal-types DIRECTORY ../src/math/internal/types)
ccmath_add_suite(simple internal-support DIRECTORY ../src/math/internal/support)

if (CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64|ARM64)$"
        AND NOT CCMATH_ENABLE_DETERMINISTIC AND NOT CCMATH_FREESTANDING)
    ccmath_add_suite(simple arm64-runtime OWN_MAIN
            SOURCES ../src/math/internal/arm64_runtime_test.cpp
            DEFINITIONS CCM_CONFIG_ENABLE_RUNTIME_CPU_DETECTION)
    target_link_options(ccmath-simple-arm64-runtime PRIVATE "LINKER:--wrap=getauxval")
endif ()

ccmath_add_suite(simple no-inline-asm SOURCES ../src/math/internal/support/rounding_mode_test.cpp
        ../src/math/basic/fma_test.cpp ../src/math/nearest/ceil_round_rint_test.cpp
        DEFINITIONS CCM_CONFIG_DISABLE_INLINE_ASM)
ccmath_add_suite(simple assume-round-nearest SOURCES ../src/math/internal/support/rounding_mode_test.cpp
        DEFINITIONS CCM_CONFIG_ASSUME_ROUND_NEAREST_ONLY CCM_CONSTEXPR_ROUNDING_MODE=FE_UPWARD)
ccmath_add_suite(simple math-fast SOURCES ../src/math/internal/support/rounding_mode_test.cpp ../src/math/trig/trig_kernel_regression_test.cpp
        DEFINITIONS CCM_MATH=CCM_MATH_FAST)
ccmath_add_suite(simple float-intermediates SOURCES ../src/math/trig/trig_kernel_regression_test.cpp
        DEFINITIONS CCM_MATH=CCM_MATH_INTERMEDIATE_COMP_IN_FLOAT)

if (NOT CCMATH_EXIT_ON_ROUNDING_FAILURE)
    ccmath_add_suite(simple exit-on-rounding-failure SOURCES ../src/math/internal/support/rounding_mode_test.cpp
            ../src/math/power/pow_correct_rounding_test.cpp
            DEFINITIONS CCM_CONFIG_EXIT_ON_ROUNDING_FAILURE)
endif ()

ccmath_add_suite(simple constexpr-fmaf-upward OWN_MAIN
        SOURCES ../src/math/basic/fma_constexpr_upward_config_test.cpp
        DEFINITIONS CCM_CONSTEXPR_ROUNDING_MODE=FE_UPWARD)

foreach (mode TONEAREST UPWARD DOWNWARD TOWARDZERO)
    string(TOLOWER "${mode}" mode_name)
    ccmath_add_suite(simple constexpr-fdim-${mode_name} OWN_MAIN
            SOURCES ../src/math/basic/fdim_constexpr_rounding_config_test.cpp
            DEFINITIONS CCM_CONSTEXPR_ROUNDING_MODE=FE_${mode})
    ccmath_add_suite(simple constexpr-subnormal-${mode_name} OWN_MAIN
            SOURCES ../src/math/subnormal_constexpr_rounding_config_test.cpp
            DEFINITIONS CCM_CONSTEXPR_ROUNDING_MODE=FE_${mode})
endforeach ()

foreach (mode UPWARD DOWNWARD TOWARDZERO)
    string(TOLOWER "${mode}" mode_name)
    ccmath_add_suite(simple constexpr-logaddexp-${mode_name} OWN_MAIN
            SOURCES ../src/math/expo/logaddexp_constexpr_rounding_config_test.cpp
            DEFINITIONS CCM_CONSTEXPR_ROUNDING_MODE=FE_${mode})

    ccmath_add_suite(simple constexpr-pow-${mode_name} OWN_MAIN
            SOURCES ../src/math/power/pow_constexpr_rounding_config_test.cpp
            DEFINITIONS CCM_CONSTEXPR_ROUNDING_MODE=FE_${mode})

    ccmath_add_suite(simple constexpr-sqrt-${mode_name} OWN_MAIN
            SOURCES ../src/math/power/sqrt_constexpr_rounding_config_test.cpp
            DEFINITIONS CCM_CONSTEXPR_ROUNDING_MODE=FE_${mode})

    ccmath_add_suite(simple constexpr-tan-${mode_name} OWN_MAIN
            SOURCES ../src/math/trig/tan_constexpr_rounding_config_test.cpp
            DEFINITIONS CCM_CONSTEXPR_ROUNDING_MODE=FE_${mode})

    if (NOT mode STREQUAL "TOWARDZERO")
        ccmath_add_suite(simple constexpr-expm1f-${mode_name} OWN_MAIN
                SOURCES ../src/math/expo/expm1_constexpr_rounding_config_test.cpp
                DEFINITIONS CCM_CONSTEXPR_ROUNDING_MODE=FE_${mode})
    endif ()
endforeach ()

ccmath_add_suite(simple abs-nonstandard-extensions OWN_MAIN
        SOURCES ../src/math/basic/abs_nonstandard_extensions_config_test.cpp
        DEFINITIONS CCM_CONFIG_NONSTANDARD_EXTENSIONS)

set(constexpr_math_sources
        ../src/math/constexpr_smoke_test.cpp
        ../src/math/extended_precision_test.cpp
        ../src/math/constexpr_errno_test.cpp
        ../src/math/errno_arithmetic_test.cpp
        ../src/math/errno_transcendentals_test.cpp)
ccmath_add_suite(simple math-constexpr SOURCES ${constexpr_math_sources})
ccmath_add_suite(simple strict-constexpr-errno SOURCES ${constexpr_math_sources}
        DEFINITIONS CCM_CONFIG_DISABLE_PERMISSIVE_ERRNO_CONSTANTS)
ccmath_add_suite(simple ext-constexpr SOURCES ../src/ext/constexpr_smoke_test.cpp)
ccmath_add_suite(simple system-math-coexistence SOURCES ../src/math/system_math_header_coexistence_test.cpp)

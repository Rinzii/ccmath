ccmath_add_suite(simple basic DIRECTORY ../src/math/basic
        EXCLUDE abs_nonstandard_extensions_config_test.cpp fma_constexpr_upward_config_test.cpp)
ccmath_add_suite(simple compare DIRECTORY ../src/math/compare)
ccmath_add_suite(simple exponential DIRECTORY ../src/math/expo EXCLUDE expm1_constexpr_rounding_config_test.cpp)
ccmath_add_suite(simple fmanip DIRECTORY ../src/math/fmanip)
ccmath_add_suite(simple misc DIRECTORY ../src/math/misc)
ccmath_add_suite(simple nearest DIRECTORY ../src/math/nearest)
ccmath_add_suite(simple power DIRECTORY ../src/math/power EXCLUDE pow_constexpr_rounding_config_test.cpp)
ccmath_add_suite(simple trigonometric DIRECTORY ../src/math/trig)
ccmath_add_suite(simple ext DIRECTORY ../src/ext EXCLUDE constexpr_smoke_test.cpp)
ccmath_add_suite(simple internal-types DIRECTORY ../src/math/internal/types)
ccmath_add_suite(simple internal-support DIRECTORY ../src/math/internal/support)

ccmath_add_suite(simple constexpr-fmaf-upward OWN_MAIN
        SOURCES ../src/math/basic/fma_constexpr_upward_config_test.cpp
        DEFINITIONS CCM_CONSTEXPR_ROUNDING_MODE=FE_UPWARD)

foreach (mode UPWARD DOWNWARD TOWARDZERO)
    string(TOLOWER "${mode}" mode_name)
    ccmath_add_suite(simple constexpr-pow-${mode_name} OWN_MAIN
            SOURCES ../src/math/power/pow_constexpr_rounding_config_test.cpp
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
        ../src/math/constexpr_errno_test.cpp
        ../src/math/errno_arithmetic_test.cpp
        ../src/math/errno_transcendentals_test.cpp)
ccmath_add_suite(simple math-constexpr SOURCES ${constexpr_math_sources})
ccmath_add_suite(simple strict-constexpr-errno SOURCES ${constexpr_math_sources}
        DEFINITIONS CCM_CONFIG_DISABLE_PERMISSIVE_ERRNO_CONSTANTS)
ccmath_add_suite(simple ext-constexpr SOURCES ../src/ext/constexpr_smoke_test.cpp)
ccmath_add_suite(simple system-math-coexistence SOURCES ../src/math/system_math_header_coexistence_test.cpp)

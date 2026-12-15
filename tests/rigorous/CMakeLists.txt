set(CCMATH_ORACLE_LOG_ROOT "" CACHE PATH "Oracle output directory")
set(CCMATH_COREMATH_ROOT "" CACHE PATH "CORE-MATH install prefix")
option(CCMATH_ENABLE_SEARCH_TOOLS "Build adversarial search tools" OFF)
option(CCMATH_ENABLE_CROSS_LIBM_TESTS "Build cross-libm pow tests" OFF)
option(CCMATH_TEST_DISABLE_RUNTIME_BUILTIN "Disable runtime builtin pow in tests" OFF)
option(CCMATH_TEST_DISABLE_FMA "Disable FMA in pow tests" OFF)
option(CCMATH_TEST_FORCE_FMA "Force FMA in pow tests" OFF)

include(../cmake/TestValidationOptions.cmake)
include(../cmake/TestOracleTargets.cmake)

ccmath_add_suite(rigorous conformance DIRECTORY ../conformance APPLY_POW_VALIDATION
        EXCLUDE fenv_disabled_test.cpp fma_software_fenv_test.cpp powl_platform_test.cpp)
ccmath_add_suite(rigorous fma-software SOURCES ../conformance/fma_software_fenv_test.cpp
        DEFINITIONS CCM_CONFIG_DISABLE_RUNTIME_BUILTIN_FMA)
ccmath_add_suite(rigorous fenv-disabled SOURCES ../conformance/fenv_disabled_test.cpp
        DEFINITIONS CCM_CONFIG_DISABLE_FENV)

file(GLOB power_boundaries CONFIGURE_DEPENDS ../src/math/power/powl_*_test.cpp)
ccmath_add_suite(rigorous power-boundaries APPLY_POW_VALIDATION
        SOURCES ../src/math/power/pow_integer_boundary_test.cpp ${power_boundaries})
ccmath_add_suite(rigorous powl-platform APPLY_POW_VALIDATION SOURCES ../conformance/powl_platform_test.cpp)

if (CCMATH_ENABLE_MPFR_TESTS OR CCMATH_ENABLE_COREMATH_TESTS)
    include(../cmake/OracleReferences.cmake)
endif ()

include(../cmake/OracleCampaignRegistry.cmake)

if (TARGET ccmath-rigorous-mpfr-powl AND CMAKE_CXX_COMPILER_ID STREQUAL "Clang" AND NOT MSVC)
    target_compile_options(ccmath-rigorous-mpfr-powl PRIVATE -Wno-error=unneeded-internal-declaration)
endif ()

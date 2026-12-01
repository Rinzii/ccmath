include(cmake/config/BuildManifest.cmake)
ccmath_manifest_apply_library_compile_definitions(ccmath)

# ccmath is header-only, so the math compiles in the consumer's translation unit.
# Deterministic mode must stop the compiler from contracting stray a*b+c into a
# hardware FMA (which would diverge between FMA and non-FMA targets). The flag has
# to be INTERFACE so it reaches consumers. MSVC does not contract under the default
# /fp:precise, so no MSVC flag is needed.
if (CCMATH_ENABLE_DETERMINISTIC)
    target_compile_options(ccmath INTERFACE
            $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-ffp-contract=off>
    )
endif ()

# MSVC runtime transcendentals call UCRT through <corecrt_math.h>.
option(CCMATH_DISABLE_SYSTEM_MATH "Do not call UCRT math on MSVC (use the generic kernels)" OFF)
if (CCMATH_DISABLE_SYSTEM_MATH)
    target_compile_definitions(ccmath INTERFACE CCM_CONFIG_DISABLE_SYSTEM_MATH)
endif ()

# Opt-in: MSVC 19.52+ /Zc:cmath swaps UCRT math for the correctly rounded LLVM libc.
option(CCMATH_ENABLE_MSVC_ZC_CMATH "Build MSVC consumers with /Zc:cmath and call its LLVM libc math (MSVC 19.52+)" OFF)
if (CCMATH_ENABLE_MSVC_ZC_CMATH)
    if (MSVC AND NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang" AND MSVC_VERSION GREATER_EQUAL 1952)
        target_compile_options(ccmath INTERFACE /Zc:cmath)
        target_compile_definitions(ccmath INTERFACE CCM_CONFIG_MSVC_ZC_CMATH)
    else ()
        message(WARNING "CCMath: CCMATH_ENABLE_MSVC_ZC_CMATH needs MSVC 19.52 or newer. Ignoring.")
    endif ()
endif ()

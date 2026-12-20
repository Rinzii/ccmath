function(ccmath_option name definition description)
    option(CCMATH_${name} "${description}" OFF)
    if (CCMATH_${name})
        target_compile_definitions(ccmath-test-headers INTERFACE CCM_CONFIG_${definition})
        if (ARGC GREATER 3)
            target_compile_options(ccmath-test-headers INTERFACE "$<$<AND:$<COMPILE_LANGUAGE:CXX>,$<NOT:$<CXX_COMPILER_ID:MSVC>>>:${ARGV3}>")
        endif ()
    endif ()
endfunction()

ccmath_option(DISABLE_RUNTIME_SIMD DISABLE_RUNTIME_SIMD
        "Disable runtime SIMD")
ccmath_option(DISABLE_INLINE_ASM DISABLE_INLINE_ASM
        "Disable inline assembly")
ccmath_option(DISABLE_ERRNO DISABLE_ERRNO
        "Disable runtime errno writes")
ccmath_option(DISABLE_PERMISSIVE_ERRNO_CONSTANTS DISABLE_PERMISSIVE_ERRNO_CONSTANTS
        "Reject errno errors in constant expressions")
ccmath_option(DISABLE_FENV DISABLE_FENV
        "Disable host floating-point environment access")
ccmath_option(ASSUME_ROUND_NEAREST_ONLY ASSUME_ROUND_NEAREST_ONLY
        "Assume round-to-nearest at runtime")
ccmath_option(FREESTANDING FREESTANDING
        "Use freestanding headers")
ccmath_option(DISABLE_REDUCED_PRECISION_POWL DISABLE_REDUCED_PRECISION_POWL
        "Disable the double fallback for powl")
ccmath_option(DISABLE_SYSTEM_MATH DISABLE_SYSTEM_MATH
        "Disable MSVC system math")
ccmath_option(ENABLE_NONSTANDARD_EXTENSIONS NONSTANDARD_EXTENSIONS
        "Enable nonstandard overloads")
ccmath_option(EXIT_ON_ROUNDING_FAILURE EXIT_ON_ROUNDING_FAILURE
        "Exit if the final rounding check is inconclusive")
ccmath_option(ENABLE_DETERMINISTIC DETERMINISTIC
        "Use deterministic math kernels" "-ffp-contract=off")

option(CCMATH_ENABLE_MSVC_ZC_CMATH "Use /Zc:cmath on MSVC 19.52 or newer" OFF)
if (CCMATH_ENABLE_MSVC_ZC_CMATH)
    if (CMAKE_CXX_COMPILER_ID STREQUAL "MSVC" AND MSVC_VERSION GREATER_EQUAL 1952)
        message(WARNING "CCMATH_ENABLE_MSVC_ZC_CMATH adds /Zc:cmath to MSVC C++ targets using CCMath.")
        target_compile_options(ccmath-test-headers INTERFACE "$<$<COMPILE_LANG_AND_ID:CXX,MSVC>:/Zc:cmath>")
        target_compile_definitions(ccmath-test-headers INTERFACE "$<$<COMPILE_LANG_AND_ID:CXX,MSVC>:CCM_CONFIG_MSVC_ZC_CMATH>")
    else ()
        message(WARNING "CCMath: CCMATH_ENABLE_MSVC_ZC_CMATH needs MSVC 19.52 or newer. Ignoring.")
    endif ()
endif ()

if (NOT DEFINED CCMATH_SIMD_PREFER)
    set(CCMATH_SIMD_PREFER DEFAULT CACHE STRING "Preferred SIMD instruction set")
    set_property(CACHE CCMATH_SIMD_PREFER PROPERTY STRINGS DEFAULT LOWEST HIGHEST)
endif ()

if (CCMATH_ENABLE_DETERMINISTIC)
    if (NOT CCMATH_SIMD_PREFER STREQUAL "DEFAULT")
        message(FATAL_ERROR "CCMath deterministic mode disables runtime SIMD. Remove CCMATH_SIMD_PREFER or disable deterministic mode.")
    endif ()

    message(WARNING "CCMath deterministic mode disables runtime SIMD and adds -ffp-contract=off to non-MSVC C++ compilations.")
    return()
endif ()

if (CCMATH_SIMD_PREFER STREQUAL "DEFAULT")
    return()
endif ()

if (CCMATH_DISABLE_RUNTIME_SIMD)
    message(WARNING "CCMath ignores CCMATH_SIMD_PREFER because runtime SIMD is disabled.")
    return()
endif ()

if (NOT CCMATH_SIMD_PREFER MATCHES "^(LOWEST|HIGHEST)$")
    message(WARNING "Ignoring unknown CCMATH_SIMD_PREFER=${CCMATH_SIMD_PREFER}")
    return()
endif ()

if (NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64|i[3-6]86|x86)$")
    return()
endif ()

if (MSVC)
    if (CCMATH_SIMD_PREFER STREQUAL "LOWEST")
        return()
    endif ()

    set(ccmath_flags /arch:AVX2 /arch:AVX)
elseif (CCMATH_SIMD_PREFER STREQUAL "LOWEST")
    set(ccmath_flags -march=x86-64)
else ()
    set(ccmath_flags -march=x86-64-v3 -march=x86-64-v2 -march=x86-64)
endif ()

include(CheckCXXCompilerFlag)
foreach (flag IN LISTS ccmath_flags)
    string(MAKE_C_IDENTIFIER "CCMATH_HAS_${flag}" supported)
    check_cxx_compiler_flag("${flag}" ${supported})
    if (${supported})
        message(WARNING "CCMATH_SIMD_PREFER=${CCMATH_SIMD_PREFER} adds ${flag} to C++ targets using CCMath.")
        target_compile_options(ccmath-test-headers INTERFACE "$<BUILD_INTERFACE:$<$<COMPILE_LANGUAGE:CXX>:${flag}>>")
        break()
    endif ()
endforeach ()

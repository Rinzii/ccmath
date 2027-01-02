include("${CMAKE_CURRENT_LIST_DIR}/ccmath-arch.cmake")
target_compile_definitions(ccmath-test-headers INTERFACE CCMATH_CONFIGURED)

function(ccmath_option name definition description)
    option(CCMATH_${name} "${description}" OFF)
    if (CCMATH_${name})
        ccmath_target_definitions(ccmath-test-headers INTERFACE CCM_CONFIG_${definition})
        if (ARGC GREATER 3)
            set(flag "${ARGV3}")
            if (CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
                set(flag "/clang:${flag}")
            endif ()
            target_compile_options(ccmath-test-headers INTERFACE
                    "$<BUILD_INTERFACE:$<$<AND:$<COMPILE_LANGUAGE:CXX>,$<NOT:$<CXX_COMPILER_ID:MSVC>>>:${flag}>>")
        endif ()
    endif ()
endfunction()

ccmath_option(DISABLE_RUNTIME_SIMD DISABLE_RUNTIME_SIMD
        "Disable packed kernels while retaining scalar instructions")
ccmath_option(ENABLE_RUNTIME_CPU_DETECTION ENABLE_RUNTIME_CPU_DETECTION
        "Detect and cache x86 or ARM64 CPU features at runtime")
ccmath_option(DISABLE_RUNTIME_BUILTIN_FMA DISABLE_RUNTIME_BUILTIN_FMA
        "Disable native fused multiply-add instructions" "-ffp-contract=off")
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
ccmath_option(ENABLE_NONSTANDARD_EXTENSIONS NONSTANDARD_EXTENSIONS
        "Enable nonstandard overloads")
ccmath_option(EXIT_ON_ROUNDING_FAILURE EXIT_ON_ROUNDING_FAILURE
        "Exit if the final rounding check is inconclusive")
ccmath_option(ENABLE_DETERMINISTIC DETERMINISTIC
        "Use deterministic math kernels" "-ffp-contract=off")

if (NOT DEFINED CCMATH_SIMD_PREFER)
    set(CCMATH_SIMD_PREFER DEFAULT CACHE STRING "x86 target (DEFAULT inherits the consumer's architecture)")
    set_property(CACHE CCMATH_SIMD_PREFER PROPERTY STRINGS DEFAULT AVX2 SSE2 LOWEST HIGHEST)
endif ()

if (CCMATH_ENABLE_DETERMINISTIC)
    if (NOT CCMATH_SIMD_PREFER STREQUAL "DEFAULT")
        message(FATAL_ERROR "CCMath deterministic mode disables runtime SIMD. Remove CCMATH_SIMD_PREFER or disable deterministic mode.")
    endif ()

    message(WARNING "CCMath deterministic mode disables runtime SIMD and adds -ffp-contract=off to non-MSVC C++ compilations.")
    return()
endif ()

ccmath_select_arch(ccmath-test-headers)

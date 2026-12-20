# Apply pow validation compile options to test and oracle targets.

function(ccmath_get_pow_validation_configuration_name OUT_VAR)
    set(_parts "")
    if (CCMATH_TEST_DISABLE_RUNTIME_BUILTIN)
        list(APPEND _parts "no-builtin")
    endif ()

    if (CCMATH_TEST_DISABLE_FMA)
        list(APPEND _parts "no-fma")
    elseif (CCMATH_TEST_FORCE_FMA)
        list(APPEND _parts "force-fma")
    endif ()

    if (CCMATH_DISABLE_RUNTIME_SIMD OR CCMATH_ENABLE_DETERMINISTIC)
        list(APPEND _parts "no-simd")
    endif ()

    if (CCMATH_DISABLE_REDUCED_PRECISION_POWL)
        list(APPEND _parts "powl-strict")
    else ()
        list(APPEND _parts "powl-fallback")
    endif ()

    list(JOIN _parts "-" _name)
    set(${OUT_VAR} "${_name}" PARENT_SCOPE)
endfunction()

function(ccmath_apply_pow_validation_options TARGET)
    if (NOT TARGET ${TARGET})
        message(FATAL_ERROR "ccmath_apply_pow_validation_options: target ${TARGET} does not exist")
    endif ()

    if (MSVC)
        target_compile_options(${TARGET} PRIVATE /fp:strict)
    elseif (CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang|AppleClang|IntelLLVM)$")
        target_compile_options(${TARGET} PRIVATE -frounding-math)
    endif ()

    if (CCMATH_TEST_DISABLE_RUNTIME_BUILTIN)
        target_compile_definitions(${TARGET} PRIVATE CCM_CONFIG_ENFORCE_COMPILE_TIME_MATH)
    endif ()

    if (CCMATH_TEST_DISABLE_FMA AND CCMATH_TEST_FORCE_FMA)
        message(FATAL_ERROR "Select only one FMA validation mode")
    endif ()

    if (CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang|AppleClang|IntelLLVM)$" AND
            CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|i[3-6]86)$")
        if (CCMATH_TEST_DISABLE_FMA)
            target_compile_options(${TARGET} PRIVATE -mno-fma)
        elseif (CCMATH_TEST_FORCE_FMA)
            target_compile_options(${TARGET} PRIVATE -mfma)
        endif ()
    endif ()

    ccmath_get_pow_validation_configuration_name(_config_name)
    target_compile_definitions(${TARGET} PRIVATE CCM_CONFIG_TEST_POW_VALIDATION_NAME="${_config_name}")
endfunction()

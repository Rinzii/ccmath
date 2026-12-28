# Helper functions for rigorous MPFR and CORE-MATH oracle executables.

include_guard(GLOBAL)

function(ccmath_oracle_target backend name source)
    set(target ccmath-rigorous-${name})
    add_executable(${target} ../shared/oracle/${source})
    target_link_libraries(${target} PRIVATE ccmath-test ccmath_oracle_references)
    if (backend STREQUAL "coremath" AND NOT WIN32)
        target_link_libraries(${target} PRIVATE m)
    endif ()

    set_property(TARGET ${target} PROPERTY CCMATH_ORACLE_BACKEND ${backend})
    ccmath_apply_pow_validation_options(${target})
    ccmath_add_test_dependencies(${target} rigorous rigorous-${backend})
endfunction()

function(ccmath_oracle_test name)
    cmake_parse_arguments(test "" "TARGET;TIMEOUT;WORKING_DIRECTORY" "" ${ARGN})
    if (NOT test_TARGET)
        set(test_TARGET ${name})
    endif ()

    set(target ccmath-rigorous-${test_TARGET})
    set(test_name ccmath-rigorous-${name})
    get_target_property(backend ${target} CCMATH_ORACLE_BACKEND)
    if (CCMATH_ORACLE_LOG_ROOT)
        set(test_WORKING_DIRECTORY "${CCMATH_ORACLE_LOG_ROOT}/${test_name}")
    elseif (NOT test_WORKING_DIRECTORY)
        set(test_WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/oracle_logs")
    endif ()

    file(MAKE_DIRECTORY "${test_WORKING_DIRECTORY}")
    add_test(NAME ${test_name} COMMAND ${target} ${test_UNPARSED_ARGUMENTS}
            WORKING_DIRECTORY "${test_WORKING_DIRECTORY}")
    set_tests_properties(${test_name} PROPERTIES
            LABELS "rigorous;${backend}"
            REQUIRED_FILES "$<TARGET_FILE:${target}>"
            TIMEOUT ${test_TIMEOUT}
            FAIL_REGULAR_EXPRESSION "SKIP path=")
endfunction()

cmake_minimum_required(VERSION 3.20)
project(ccmath-tests LANGUAGES CXX)
enable_testing()

option(CCMATH_BUILD_SIMPLE_TESTS "Build unit tests" ON)
option(CCMATH_BUILD_RIGOROUS_TESTS "Build rigorous validation" OFF)
option(CCMATH_ENABLE_MPFR_TESTS "Enable MPFR oracle tests" OFF)
option(CCMATH_ENABLE_COREMATH_TESTS "Enable CORE-MATH oracle tests" OFF)

if ((CCMATH_ENABLE_MPFR_TESTS OR CCMATH_ENABLE_COREMATH_TESTS) AND NOT CCMATH_BUILD_RIGOROUS_TESTS)
    message(FATAL_ERROR "Oracle backends require CCMATH_BUILD_RIGOROUS_TESTS=ON")
endif ()

if (NOT CCMATH_BUILD_SIMPLE_TESTS AND NOT CCMATH_BUILD_RIGOROUS_TESTS)
    return()
endif ()

if (NOT CMAKE_CXX_STANDARD)
    if (CCMATH_DESIRED_CXX_STANDARD)
        string(REPLACE "cxx_std_" "" CMAKE_CXX_STANDARD "${CCMATH_DESIRED_CXX_STANDARD}")
    else ()
        set(CMAKE_CXX_STANDARD 17)
    endif ()
endif ()

add_library(ccmath-test-headers INTERFACE)
target_include_directories(ccmath-test-headers INTERFACE . shared)
target_compile_features(ccmath-test-headers INTERFACE cxx_std_17)

if (TARGET ccmath::ccmath)
    target_link_libraries(ccmath-test-headers INTERFACE ccmath::ccmath)
else ()
    set(CCMATH_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../include" CACHE PATH "Directory containing the CCMath headers")
    if (NOT EXISTS "${CCMATH_INCLUDE_DIR}/ccmath/ccmath.hpp")
        message(FATAL_ERROR "Set CCMATH_INCLUDE_DIR to the directory containing ccmath/ccmath.hpp")
    endif ()

    target_include_directories(ccmath-test-headers INTERFACE "${CCMATH_INCLUDE_DIR}")
    include(cmake/LibraryOptions.cmake)
endif ()

include(cmake/GoogleTestDependency.cmake)
add_library(ccmath-test STATIC ccmath_test_main.cpp)
target_link_libraries(ccmath-test PUBLIC ccmath-test-headers GTest::gtest)

if (MSVC)
    target_compile_options(ccmath-test PRIVATE /W3)
elseif (CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    target_compile_options(ccmath-test PRIVATE -Wno-everything)
elseif (CMAKE_CXX_COMPILER_ID MATCHES "GNU|IntelLLVM")
    target_compile_options(ccmath-test PRIVATE -Wno-all -Wno-extra -Wno-conversion -Wno-pedantic -Wno-sign-conversion -Wno-error)
endif ()

include(cmake/TestCtestTargets.cmake)

function(ccmath_add_suite label name)
    cmake_parse_arguments(suite "OWN_MAIN;APPLY_POW_VALIDATION" "DIRECTORY" "EXCLUDE;SOURCES;DEFINITIONS" ${ARGN})

    if (suite_DIRECTORY)
        file(GLOB sources CONFIGURE_DEPENDS RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}/${suite_DIRECTORY}" "${suite_DIRECTORY}/*_test.cpp")
        if (suite_EXCLUDE)
            list(REMOVE_ITEM sources ${suite_EXCLUDE})
        endif ()

        list(TRANSFORM sources PREPEND "${suite_DIRECTORY}/")
        list(APPEND suite_SOURCES ${sources})
    endif ()

    set(target ccmath-${label}-${name})
    add_executable(${target} ${suite_SOURCES})
    ccmath_add_test_dependencies(${target} ${label})

    if (suite_OWN_MAIN)
        target_link_libraries(${target} PRIVATE ccmath-test-headers)
        list(APPEND label standalone)
    else ()
        target_link_libraries(${target} PRIVATE ccmath-test)
    endif ()

    if (suite_APPLY_POW_VALIDATION)
        ccmath_apply_pow_validation_options(${target})
    endif ()

    target_compile_definitions(${target} PRIVATE ${suite_DEFINITIONS})
    add_test(NAME ${target} COMMAND ${target})
    set_tests_properties(${target} PROPERTIES LABELS "${label}")
endfunction()

if (CCMATH_BUILD_SIMPLE_TESTS)
    add_subdirectory(unit)
endif ()

if (CCMATH_BUILD_RIGOROUS_TESTS)
    add_subdirectory(rigorous)
endif ()

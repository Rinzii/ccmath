cmake_minimum_required(VERSION 3.20 FATAL_ERROR)

project(ccmath-fuzzing LANGUAGES CXX)

if (NOT TARGET ccmath::ccmath)
    find_package(ccmath CONFIG REQUIRED)
endif ()

if (NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    message(FATAL_ERROR "CCMath fuzzing requires Clang with libFuzzer (-fsanitize=fuzzer).")
endif ()

enable_testing()
include(cmake/CcmLibFuzzer.cmake)

ccmath_detect_libfuzzer()

if (NOT CCMATH_LIBFUZZER_AVAILABLE)
    message(FATAL_ERROR
            "libFuzzer link probe failed with ${CMAKE_CXX_COMPILER}. "
            "Use a Clang toolchain that ships libFuzzer (full LLVM Clang, not Apple Clang), "
            "or set LIB_FUZZING_ENGINE for OSS-Fuzz-style builds. "
            "Reconfigure with -DCMAKE_CXX_COMPILER=... pointing at that toolchain.")
endif ()

option(CCMATH_FUZZ_GENERIC "Fuzz the generic kernels instead of the public dispatch" OFF)

set(CCMATH_FUZZ_ROOT ${CMAKE_CURRENT_SOURCE_DIR})
include(cmake/CcmFuzzHelpers.cmake)
include(../tests/cmake/OracleReferences.cmake)

add_custom_target(ccmath-fuzz-all)
add_custom_target(ccmath-fuzz-campaign-all)

file(GLOB drivers CONFIGURE_DEPENDS "src/math/*_fuzz.cpp")
foreach (source IN LISTS drivers)
    get_filename_component(name "${source}" NAME)
    string(REPLACE "_fuzz.cpp" "" module "${name}")
    set(target ccmath-fuzz-${module})
    ccmath_add_fuzz_target(${target} "${source}")
    target_link_libraries(${target} PRIVATE ccmath_oracle_references)
    add_dependencies(ccmath-fuzz-all ${target})
    add_dependencies(ccmath-fuzz-campaign-all ${target}-campaign)
endforeach ()

set(_ccmath_fuzz_smoke_ctest_args --output-on-failure --no-tests=error -L fuzz)
if (CMAKE_CONFIGURATION_TYPES)
    list(APPEND _ccmath_fuzz_smoke_ctest_args -C $<CONFIG>)
endif ()

add_custom_target(ccmath-fuzz-smoke
        COMMAND ${CMAKE_CTEST_COMMAND} ${_ccmath_fuzz_smoke_ctest_args}
        WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
        USES_TERMINAL
        COMMENT "Running all fuzz smoke tests")
add_dependencies(ccmath-fuzz-smoke ccmath-fuzz-all)

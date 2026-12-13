cmake_minimum_required(VERSION 3.20 FATAL_ERROR)

project(ccmath-benchmark LANGUAGES CXX)

option(CCM_BENCH_BASIC "Enable basic benchmarks" OFF)
option(CCM_BENCH_COMPARE "Enable comparison benchmarks" OFF)
option(CCM_BENCH_POWER "Enable power benchmarks" OFF)
option(CCM_BENCH_NEAREST "Enable nearest benchmarks" ON)
option(CCM_BENCH_ALL "Enable all benchmarks" OFF)
option(CCM_BENCHMARK_COMPARISONS "Benchmark comparisons with external math libraries" ON)
option(CCM_BENCHMARK_GCEM "Benchmark GCEM runtime comparisons" OFF)

if (CMAKE_BUILD_TYPE STREQUAL "Debug")
    set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Build type" FORCE)
endif ()

if (NOT TARGET ccmath)
    find_package(ccmath CONFIG REQUIRED)
endif ()

set(CCMATH_BENCH_ROOT ${CMAKE_CURRENT_SOURCE_DIR})
include(${CCMATH_BENCH_ROOT}/cmake/BenchmarkEnvironment.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/BenchmarkLibms.cmake)
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/kernel-references.json" CONTENT "${references}\n")
include(${CMAKE_CURRENT_SOURCE_DIR}/../cmake/config/BenchmarkModuleRegistry.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/../cmake/helpers/CcmBenchHelpers.cmake)

ccmath_apply_bench_registry()

if (TARGET ccm_benchmark_standard AND CCM_BENCHMARK_COMPARISONS AND CMAKE_SYSTEM_NAME MATCHES "^(Linux|Darwin)$"
        AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|aarch64|arm64)$")
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    execute_process(
        COMMAND "${Python3_EXECUTABLE}" -B -c [=[
from registry import CCMATH_PATH_ARITIES
for op, arity in CCMATH_PATH_ARITIES.items():
    kernel = {1: "Unary", 2: "Binary"}[arity]
    print(f'if (operation == "{op}") return run<{kernel}>("{op}", argument, ccm::_internal::gen::{op}_gen<double>, std::{op});')
]=]
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/src/standard"
        OUTPUT_VARIABLE profile_calls
        COMMAND_ERROR_IS_FATAL ANY)
    file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/profiles/profile_calls.inc" CONTENT "${profile_calls}")
    add_executable(ccm_benchmark_profiles EXCLUDE_FROM_ALL src/standard/profiles.cpp)
    target_link_libraries(ccm_benchmark_profiles PRIVATE ccmath::ccmath ccmath::bench_libms benchmark::benchmark)
    target_include_directories(ccm_benchmark_profiles PRIVATE "${CCMATH_BENCH_ROOT}" "${CMAKE_CURRENT_BINARY_DIR}/profiles")
    target_compile_features(ccm_benchmark_profiles PRIVATE cxx_std_20)
    target_compile_options(ccm_benchmark_profiles PRIVATE -O3 -fno-lto -fno-fast-math -ffp-contract=off)
    if (CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64)$")
        target_compile_options(ccm_benchmark_profiles PRIVATE -mavx2 -mfma)
    endif ()
    target_link_options(ccm_benchmark_profiles PRIVATE -fno-lto)
    set_target_properties(ccm_benchmark_profiles PROPERTIES
            INTERPROCEDURAL_OPTIMIZATION OFF
            RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/profiles")
endif ()

ccmath_bench_module_enabled(power _ccmath_power_benchmarks)
if (_ccmath_power_benchmarks)
    set(_ccmath_pow_compilers AppleClang Clang GNU IntelLLVM)
    if (CMAKE_CXX_COMPILER_ID IN_LIST _ccmath_pow_compilers AND NOT MSVC AND "cxx_std_23" IN_LIST CMAKE_CXX_COMPILE_FEATURES)
        add_subdirectory(src/math/power/pow pow)
    else ()
        message(STATUS "Skipping the pow runtime campaign, which needs a GNU-style C++23 compiler")
    endif ()
endif ()

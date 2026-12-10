cmake_minimum_required(VERSION 3.20 FATAL_ERROR)

project(ccmath-benchmark LANGUAGES CXX)

option(CCM_BENCH_BASIC "Enable basic benchmarks" OFF)
option(CCM_BENCH_COMPARE "Enable comparison benchmarks" OFF)
option(CCM_BENCH_POWER "Enable power benchmarks" OFF)
option(CCM_BENCH_NEAREST "Enable nearest benchmarks" ON)
option(CCM_BENCH_ALL "Enable all benchmarks" OFF)
option(CCM_BENCHMARK_COMPARISONS "Benchmark comparisons with external math libraries" ON)

if (CMAKE_BUILD_TYPE STREQUAL "Debug")
    set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Build type" FORCE)
endif ()

if (NOT TARGET ccmath)
    find_package(ccmath CONFIG REQUIRED)
endif ()

set(CCMATH_BENCH_ROOT ${CMAKE_CURRENT_SOURCE_DIR})
if (CCM_BENCHMARK_COMPARISONS)
    include(${CMAKE_CURRENT_SOURCE_DIR}/../cmake/config/FindMpfrGmp.cmake)
    if (NOT TARGET ccmath::mpfr_oracle)
        message(FATAL_ERROR "Benchmark comparisons require MPFR and GMP development libraries discoverable by pkg-config.")
    endif ()
endif ()

include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/BenchmarkLibms.cmake)
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/kernel-references.json" CONTENT "${references}\n")
include(${CMAKE_CURRENT_SOURCE_DIR}/../cmake/config/BenchmarkModuleRegistry.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/../cmake/helpers/CcmBenchHelpers.cmake)

ccmath_apply_bench_registry()

ccmath_bench_module_enabled(power _ccmath_power_benchmarks)
if (_ccmath_power_benchmarks)
    set(_ccmath_pow_compilers AppleClang Clang GNU)
    if (CMAKE_CXX_COMPILER_ID IN_LIST _ccmath_pow_compilers AND NOT MSVC AND "cxx_std_23" IN_LIST CMAKE_CXX_COMPILE_FEATURES)
        add_subdirectory(src/math/power/pow pow)
    else ()
        message(STATUS "Skipping the pow runtime campaign, which needs a GNU-style C++23 compiler")
    endif ()
endif ()

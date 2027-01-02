cmake_minimum_required(VERSION 3.20 FATAL_ERROR)

project(ccmath-benchmark LANGUAGES CXX)

option(CCM_BENCH_ALL "Enable all benchmarks" OFF)
option(CCM_BENCH_SUITE "Build isolated throughput and latency executables" OFF)
option(CCM_BENCHMARK_COMPARISONS "Benchmark comparisons with external math libraries" ON)
option(CCM_BENCHMARK_GCEM "Benchmark GCEM runtime comparisons" OFF)

if (NOT TARGET ccmath::ccmath)
    find_package(ccmath CONFIG REQUIRED)
endif ()

if (NOT TARGET benchmark::benchmark)
    find_package(benchmark CONFIG REQUIRED)
endif ()

set(CCMATH_BENCH_ROOT ${CMAKE_CURRENT_SOURCE_DIR})
include(${CCMATH_BENCH_ROOT}/cmake/BenchmarkEnvironment.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/BenchmarkLibms.cmake)
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/kernel-references.json" CONTENT "${references}\n")

add_custom_target(ccm_benchmark_all)
file(GLOB families CONFIGURE_DEPENDS RELATIVE "${CCMATH_BENCH_ROOT}/src/math" "src/math/*")
foreach (family IN LISTS families)
    file(GLOB drivers CONFIGURE_DEPENDS "src/math/${family}/*.bench.cpp")
    if (NOT drivers)
        continue()
    endif ()

    set(enabled_by_default OFF)
    if (family STREQUAL "nearest")
        set(enabled_by_default ON)
    endif ()

    string(TOUPPER "${family}" key)
    option(CCM_BENCH_${key} "Enable ${family} benchmarks" ${enabled_by_default})
    if (NOT (CCM_BENCH_ALL OR CCM_BENCH_${key}))
        continue()
    endif ()

    foreach (source IN LISTS drivers)
        get_filename_component(name "${source}" NAME_WE)
        set(target ccm_benchmark_${name})
        add_executable(${target} "${source}")
        target_link_libraries(${target} PRIVATE ccmath::ccmath benchmark::benchmark ccmath::bench_libms)
        target_include_directories(${target} PRIVATE shared .)
        target_compile_features(${target} PRIVATE cxx_std_17)
        add_dependencies(ccm_benchmark_all ${target})
    endforeach ()
endforeach ()

set(_standard_default OFF)
if (CCM_BENCH_ALL AND NOT CMAKE_CROSSCOMPILING AND NOT MSVC AND CMAKE_CXX_COMPILER_ID MATCHES "^(AppleClang|Clang|GNU|IntelLLVM)$"
        AND "cxx_std_20" IN_LIST CMAKE_CXX_COMPILE_FEATURES)
    set(_standard_default ON)
endif ()
option(CCM_BENCH_STANDARD_CAMPAIGN "Enable the benchmark campaign for public math and extension functions" ${_standard_default})
if (CCM_BENCH_STANDARD_CAMPAIGN OR CCM_BENCH_SUITE)
    add_subdirectory(src/standard standard)
    if (CCM_BENCH_SUITE)
        add_dependencies(ccm_benchmark_all ccm_benchmark_suite)
    else ()
        add_dependencies(ccm_benchmark_all ccm_benchmark_standard)
    endif ()
endif ()

if (TARGET ccm_benchmark_standard AND CCM_BENCHMARK_COMPARISONS AND CMAKE_SYSTEM_NAME MATCHES "^(Linux|Darwin)$"
        AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|aarch64|arm64)$")
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    execute_process(
        COMMAND "${Python3_EXECUTABLE}" -B -c [=[
from registry import CCMATH_PATH_ARITIES, OPERANDS, generic_symbol
for op, arity in CCMATH_PATH_ARITIES.items():
    kernel = {1: "Unary", 2: "Binary"}[arity]
    names = OPERANDS[:arity]
    params = ", ".join("double " + name for name in names)
    call = f'{generic_symbol(op)}({", ".join(names)})'
    print(f'if (operation == "{op}") return run<{kernel}>("{op}", argument, +[]({params}) {{ return {call}; }});')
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

if (CCM_BENCH_ALL OR CCM_BENCH_POWER)
    set(_ccmath_pow_compilers AppleClang Clang GNU IntelLLVM)
    if (CMAKE_CXX_COMPILER_ID IN_LIST _ccmath_pow_compilers AND NOT MSVC AND "cxx_std_23" IN_LIST CMAKE_CXX_COMPILE_FEATURES)
        add_subdirectory(src/math/power/pow pow)
    else ()
        message(STATUS "Skipping the pow runtime campaign, which needs a GNU-style C++23 compiler")
    endif ()
endif ()

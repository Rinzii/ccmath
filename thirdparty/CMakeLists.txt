cmake_minimum_required(VERSION 3.18)
project(ccmath-ext LANGUAGES CXX)

include(FetchContent)

set(CCMATH_BENCHMARK_VERSION v1.9.1)

# Disable benchmark’s own tests
set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
        benchmark
        GIT_REPOSITORY https://github.com/google/benchmark.git
        GIT_TAG ${CCMATH_BENCHMARK_VERSION}
        GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(benchmark)

if (CMAKE_CXX_COMPILER_ID MATCHES "Clang|IntelLLVM")
    include(CheckCXXCompilerFlag)
    check_cxx_compiler_flag("-Wc2y-extensions" CCMATH_BENCHMARK_C2Y_WARNING)
    if (CCMATH_BENCHMARK_C2Y_WARNING)
        target_compile_options(benchmark PRIVATE -Wno-c2y-extensions)
        target_compile_options(benchmark_main PRIVATE -Wno-c2y-extensions)
    endif ()
endif ()

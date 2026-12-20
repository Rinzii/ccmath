cmake_minimum_required(VERSION 3.18)
project(ccmath-ext LANGUAGES CXX)

include(FetchContent)

set(CCMATH_BENCHMARK_VERSION c58e6d0710581e3a08d65c349664128a8d9a2461)

# Disable benchmark’s own tests
set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
        benchmark
        GIT_REPOSITORY https://github.com/google/benchmark.git
        GIT_TAG ${CCMATH_BENCHMARK_VERSION}
)
FetchContent_MakeAvailable(benchmark)

if (CCMATH_DISABLE_INLINE_ASM)
    target_compile_definitions(benchmark PUBLIC BENCHMARK_HAS_NO_INLINE_ASSEMBLY=)
endif ()

if (CMAKE_CXX_COMPILER_ID MATCHES "Clang|IntelLLVM")
    include(CheckCXXCompilerFlag)
    check_cxx_compiler_flag("-Wc2y-extensions" CCMATH_BENCHMARK_C2Y_WARNING)
    if (CCMATH_BENCHMARK_C2Y_WARNING)
        target_compile_options(benchmark PRIVATE -Wno-c2y-extensions)
        target_compile_options(benchmark_main PRIVATE -Wno-c2y-extensions)
    endif ()
endif ()

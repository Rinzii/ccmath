cmake_minimum_required(VERSION 3.18)
project(ccmath-ext LANGUAGES CXX)

include(FetchContent)
include("${CMAKE_CURRENT_LIST_DIR}/../tests/cmake/ArchiveOptions.cmake")

# Disable benchmark’s own tests
set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)

ccmath_archive_options(benchmark archive_options)
FetchContent_Declare(
        benchmark
        ${archive_options}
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

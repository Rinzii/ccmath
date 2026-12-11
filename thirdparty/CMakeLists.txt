cmake_minimum_required(VERSION 3.18)
project(ccmath-ext LANGUAGES CXX)

include(FetchContent)
#
# Versions
#
set(CCMATH_BENCHMARK_VERSION v1.9.1)
set(CCMATH_GTEST_VERSION v1.15.2)


#
# Fetch Google Benchmark if building benchmarks or showcase
#
if (CCMATH_BUILD_BENCHMARKS OR CCMATH_BUILD_SHOWCASE)
    # Disable benchmark’s own tests
    set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)

    FetchContent_Declare(
            benchmark
            GIT_REPOSITORY https://github.com/google/benchmark.git
            GIT_TAG ${CCMATH_BENCHMARK_VERSION}
            GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(benchmark)
    if (CMAKE_CXX_COMPILER_ID STREQUAL "IntelLLVM")
        include(CheckCXXCompilerFlag)
        check_cxx_compiler_flag("-Wc2y-extensions" CCMATH_BENCHMARK_C2Y_WARNING)
        if (CCMATH_BENCHMARK_C2Y_WARNING)
            target_compile_options(benchmark PRIVATE -Wno-c2y-extensions)
            target_compile_options(benchmark_main PRIVATE -Wno-c2y-extensions)
        endif ()
    endif ()
endif ()

if (CCMATH_BUILD_TESTS)
    if (CCMATH_DESIRED_CXX_STANDARD AND NOT CMAKE_CXX_STANDARD)
        string(REGEX REPLACE "cxx_std_" "" _ccmath_requested_cxx_std "${CCMATH_DESIRED_CXX_STANDARD}")
        set(CMAKE_CXX_STANDARD "${_ccmath_requested_cxx_std}")
        set(CMAKE_CXX_STANDARD_REQUIRED ON)
        set(CMAKE_CXX_EXTENSIONS OFF)
    endif ()

    # GTest config
    if (WIN32)
        set(gtest_force_shared_crt ON)
        set(gtest_disable_pthreads ON)
    endif ()
    set(BUILD_GMOCK OFF)
    set(INSTALL_GTEST OFF)
    set(gtest_build_samples OFF)
    set(gtest_build_tests OFF)

    # --- GTest ---
    if (CCMATH_FIND_GTEST_PACKAGE)
        # Use a pre-installed GTest if requested
        find_package(GTest REQUIRED)
        if (NOT TARGET gtest::gtest)
            add_library(ccmath-system-gtest INTERFACE)
            target_link_libraries(ccmath-system-gtest INTERFACE GTest::gtest)
            add_library(gtest::gtest ALIAS ccmath-system-gtest)
        endif ()
    else ()
        FetchContent_Declare(
                googletest
                GIT_REPOSITORY https://github.com/google/googletest.git
                GIT_TAG ${CCMATH_GTEST_VERSION}
                GIT_SHALLOW TRUE
        )
        FetchContent_MakeAvailable(googletest)
        if (APPLE AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
            target_compile_definitions(gtest PRIVATE _Static_assert=static_assert)
        endif ()
        # For Clang, silence some warnings in GTest itself
        if (CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
            target_compile_options(gtest PRIVATE
                    -Wno-everything
                    -Wno-sign-conversion
            )
        endif ()
        if (CMAKE_CXX_COMPILER_ID STREQUAL "IntelLLVM" OR CMAKE_CXX_COMPILER_ID STREQUAL "Intel")
            set(HAVE_STD_REGEX CACHE BOOL ON "")
        endif ()

        # Provide an ALIAS target if needed
        if (NOT TARGET gtest::gtest)
            add_library(gtest::gtest ALIAS gtest)
        endif ()
    endif ()
endif ()

#
# Main library
#
add_library(ccmath-ext INTERFACE)
add_library(ccmath::ext ALIAS ccmath-ext)

#
# Link dependencies conditionally
#
if (CCMATH_BUILD_TESTS)
    target_link_libraries(ccmath-ext INTERFACE gtest::gtest)
endif ()

if (CCMATH_BUILD_BENCHMARKS OR CCMATH_BUILD_SHOWCASE)
    target_link_libraries(ccmath-ext INTERFACE benchmark::benchmark)
endif ()

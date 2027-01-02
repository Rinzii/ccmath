if (TARGET GTest::gtest)
    return()
endif ()

option(CCMATH_FIND_GTEST_PACKAGE "Use an installed GoogleTest" OFF)
if (CCMATH_FIND_GTEST_PACKAGE)
    find_package(GTest REQUIRED)
    return()
endif ()

include(FetchContent)
include("${CMAKE_CURRENT_LIST_DIR}/ArchiveOptions.cmake")

set(BUILD_GMOCK OFF)
set(INSTALL_GTEST OFF)

if (WIN32)
    set(gtest_force_shared_crt ON)
    set(gtest_disable_pthreads ON)
endif ()

if (CMAKE_CXX_COMPILER_ID MATCHES "^(Intel|IntelLLVM)$")
    set(HAVE_STD_REGEX CACHE BOOL ON "")
endif ()

# Rebuild tests on GoogleTest downgrades too.
ccmath_archive_options(googletest archive_options)
string(REPLACE "\\" "/" googletest_download_dir "$ENV{CCMATH_DOWNLOAD_CACHE}")
FetchContent_Declare(googletest
        DOWNLOAD_DIR "${googletest_download_dir}"
        ${archive_options})
FetchContent_MakeAvailable(googletest)

if (APPLE AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_compile_definitions(gtest PRIVATE _Static_assert=static_assert)
endif ()

if (CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    target_compile_options(gtest PRIVATE -Wno-everything)
endif ()

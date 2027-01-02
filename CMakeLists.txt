cmake_minimum_required(VERSION 3.18)

project(ccmath VERSION 0.4.0 LANGUAGES CXX)

add_library(ccmath INTERFACE)
add_library(ccmath::ccmath ALIAS ccmath)
target_compile_features(ccmath INTERFACE cxx_std_17)
target_include_directories(ccmath INTERFACE "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")

if (CMAKE_CXX_STANDARD MATCHES "^(98|11|14)$")
    message(WARNING "Targets linking CCMath require at least C++17. CMake may raise their language standard.")
endif ()

if (CCMATH_DESIRED_CXX_STANDARD MATCHES "^cxx_std_(98|11|14)$")
    message(FATAL_ERROR "CCMath requires C++17 or newer. Remove CCMATH_DESIRED_CXX_STANDARD or select a supported standard.")
elseif (CCMATH_DESIRED_CXX_STANDARD AND CMAKE_CXX_STANDARD AND NOT CCMATH_DESIRED_CXX_STANDARD STREQUAL "cxx_std_${CMAKE_CXX_STANDARD}")
    message(WARNING "CCMath uses CMAKE_CXX_STANDARD=${CMAKE_CXX_STANDARD} and ignores CCMATH_DESIRED_CXX_STANDARD=${CCMATH_DESIRED_CXX_STANDARD}.")
elseif (CCMATH_DESIRED_CXX_STANDARD)
    target_compile_features(ccmath INTERFACE "$<BUILD_INTERFACE:${CCMATH_DESIRED_CXX_STANDARD}>")
endif ()

include(cmake/LibraryOptions.cmake)
include(modules/ccmath-module.cmake)

string(COMPARE EQUAL "${CMAKE_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}" ccmath_top_level)
option(CCMATH_INSTALL "Install CCMath headers and CMake targets" ${ccmath_top_level})
if (CCMATH_INSTALL)
    include(GNUInstallDirs)
    include(CMakePackageConfigHelpers)
    set(ccmath_package_dir "${CMAKE_INSTALL_LIBDIR}/cmake/ccmath")
    install(DIRECTORY include/ccmath DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}" FILES_MATCHING PATTERN "*.hpp")

    install(FILES
            modules/ccmath.all.cppm
            modules/ccmath.cppm
            modules/ccmath.ext.cppm
            modules/ccmath.numbers.cppm
            modules/ccmath-x86.cpp
            modules/ccmath.ext.inc
            modules/ccmath.inc
            modules/ccmath.numbers.inc
            modules/ccmath-module.cmake
            DESTINATION "${ccmath_package_dir}/modules")

    install(TARGETS ccmath EXPORT ccmath-targets INCLUDES DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
    install(EXPORT ccmath-targets NAMESPACE ccmath:: DESTINATION "${ccmath_package_dir}")
    write_basic_package_version_file(ccmath-config-version.cmake COMPATIBILITY SameMajorVersion ARCH_INDEPENDENT)
    install(FILES cmake/ccmath-config.cmake cmake/ccmath-arch.cmake "${CMAKE_CURRENT_BINARY_DIR}/ccmath-config-version.cmake" DESTINATION "${ccmath_package_dir}")
endif ()

if (ccmath_top_level OR CCMATH_BUILD_TESTS OR CCMATH_BUILD_EXAMPLES OR CCMATH_BUILD_BENCHMARKS OR
        CCMATH_BUILD_SHOWCASE OR CCMATH_BUILD_FUZZING OR CCMATH_ENABLE_POW_PROOFS)
    include(cmake/config/DeveloperTargets.cmake OPTIONAL)
endif ()

cmake_minimum_required(VERSION 3.18)

project(ccmath VERSION 0.4.0 LANGUAGES CXX)

add_library(ccmath INTERFACE)
add_library(ccmath::ccmath ALIAS ccmath)
set(CCMATH_DESIRED_CXX_STANDARD cxx_std_17 CACHE STRING "Minimum C++ standard for CCMath")
target_compile_features(ccmath INTERFACE ${CCMATH_DESIRED_CXX_STANDARD})
target_include_directories(ccmath INTERFACE "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")

include(cmake/LibraryOptions.cmake)

string(COMPARE EQUAL "${CMAKE_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}" ccmath_top_level)
option(CCMATH_INSTALL "Install CCMath headers and CMake targets" ${ccmath_top_level})
if (CCMATH_INSTALL)
    include(GNUInstallDirs)
    include(CMakePackageConfigHelpers)
    set(ccmath_package_dir "${CMAKE_INSTALL_LIBDIR}/cmake/ccmath")
    install(DIRECTORY include/ccmath DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}" FILES_MATCHING PATTERN "*.hpp")
    install(TARGETS ccmath EXPORT ccmath-targets INCLUDES DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
    install(EXPORT ccmath-targets NAMESPACE ccmath:: DESTINATION "${ccmath_package_dir}")
    write_basic_package_version_file(ccmath-config-version.cmake COMPATIBILITY SameMajorVersion ARCH_INDEPENDENT)
    install(FILES cmake/ccmath-config.cmake "${CMAKE_CURRENT_BINARY_DIR}/ccmath-config-version.cmake" DESTINATION "${ccmath_package_dir}")
endif ()

if (ccmath_top_level OR CCMATH_BUILD_TESTS OR CCMATH_BUILD_EXAMPLES OR CCMATH_BUILD_BENCHMARKS OR
        CCMATH_BUILD_SHOWCASE OR CCMATH_BUILD_FUZZING OR CCMATH_ENABLE_POW_PROOFS)
    include(cmake/config/DeveloperTargets.cmake OPTIONAL)
endif ()

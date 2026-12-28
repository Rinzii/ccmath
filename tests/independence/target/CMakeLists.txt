cmake_minimum_required(VERSION 3.18)
project(ccmath-target-check LANGUAGES CXX)

if (CCMATH_PACKAGE_PREFIX)
    find_package(ccmath CONFIG REQUIRED PATHS "${CCMATH_PACKAGE_PREFIX}" NO_DEFAULT_PATH)
else ()
    add_subdirectory(../../.. ccmath-subproject)
endif ()

add_executable(cpu-target check.cpp)
target_link_libraries(cpu-target PRIVATE ccmath::ccmath)
if (CCMATH_EXPECT_TARGET)
    target_compile_definitions(cpu-target PRIVATE CCMATH_EXPECT_${CCMATH_EXPECT_TARGET})
endif ()

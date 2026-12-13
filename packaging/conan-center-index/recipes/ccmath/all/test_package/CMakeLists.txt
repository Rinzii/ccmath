cmake_minimum_required(VERSION 3.15)
project(test_package LANGUAGES CXX)

find_package(ccmath CONFIG REQUIRED)

get_target_property(ccmath_features ccmath::ccmath INTERFACE_COMPILE_FEATURES)
if(NOT "cxx_std_17" IN_LIST ccmath_features)
    message(FATAL_ERROR "ccmath::ccmath must require C++17")
endif()

add_executable(test_package test_package.cpp)
target_link_libraries(test_package PRIVATE ccmath::ccmath)
target_compile_definitions(test_package PRIVATE
    "EXPECTED_CCMATH_VERSION=CCMATH_TO_VERSION(${ccmath_VERSION_MAJOR},${ccmath_VERSION_MINOR},${ccmath_VERSION_PATCH})")

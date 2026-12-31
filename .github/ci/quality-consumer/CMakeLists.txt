cmake_minimum_required(VERSION 3.18...3.28)
project(ccmath-consumer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if (CCMATH_PACKAGE_PREFIX)
    find_package(ccmath CONFIG REQUIRED PATHS "${CCMATH_PACKAGE_PREFIX}" NO_DEFAULT_PATH)
else ()
    add_subdirectory(subprojects/ccmath)
endif ()

if (TARGET ccmath::module)
    message(FATAL_ERROR "The module must be opt-in")
endif ()

if (CCMATH_FREESTANDING)
    add_library(freestanding-consumer OBJECT main.cpp)
    target_link_libraries(freestanding-consumer PRIVATE ccmath::ccmath)
    target_compile_options(freestanding-consumer PRIVATE -ffreestanding -fno-rtti)
    set_property(TARGET freestanding-consumer PROPERTY CXX_COMPILER_LAUNCHER bash "${CMAKE_CURRENT_SOURCE_DIR}/check-freestanding.sh")
elseif (CCMATH_ENABLE_NONSTANDARD_EXTENSIONS AND NOT CCMATH_TEST_MODULE)
    add_executable(extension-consumer abs_nonstandard_extensions_config_test.cpp)
    target_link_libraries(extension-consumer PRIVATE ccmath::ccmath)
else ()
    add_executable(consumer main.cpp)
    target_link_libraries(consumer PRIVATE ccmath::ccmath)
endif ()

if (CCMATH_TEST_MODULE)
    ccmath_enable_module()
    ccmath_enable_module()

    target_compile_definitions(consumer PRIVATE CCMATH_TEST_CXX17)

    add_library(module-header OBJECT module_header.cpp)
    target_link_libraries(module-header PRIVATE ccmath::ccmath)

    add_executable(module-consumer module.cpp module_extensions.cpp module_numbers.cpp)
    target_link_libraries(module-consumer PRIVATE ccmath::module module-header)
    if (CCMATH_TEST_MODULE_OPTIONS)
        target_compile_definitions(module-consumer PRIVATE CCMATH_TEST_MODULE_OPTIONS)
    endif ()

    enable_testing()
    add_test(NAME headers-cxx17 COMMAND consumer)
    add_test(NAME module-cxx20 COMMAND module-consumer)

    add_library(config-mismatch OBJECT EXCLUDE_FROM_ALL config_mismatch.cpp)
    target_link_libraries(config-mismatch PRIVATE ccmath::ccmath)
    add_test(NAME rejects-config-mismatch
            COMMAND ${CMAKE_COMMAND} --build "${CMAKE_CURRENT_BINARY_DIR}" --target config-mismatch)
    set_tests_properties(rejects-config-mismatch PROPERTIES
            PASS_REGULAR_EXPRESSION "CCM_CONFIG_DETERMINISTIC conflicts with the CCMath target")
endif ()

get_target_property(features ccmath::ccmath INTERFACE_COMPILE_FEATURES)
if (NOT features STREQUAL "cxx_std_17")
    message(FATAL_ERROR "The CCMath headers must require only C++17, got ${features}")
endif ()

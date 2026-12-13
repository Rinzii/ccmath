cmake_minimum_required(VERSION 3.18)
project(ccmath_consumer LANGUAGES CXX)

find_package(ccmath ${EXPECTED_VERSION} EXACT CONFIG REQUIRED)

add_executable(ccmath_consumer main.cpp)
set_target_properties(ccmath_consumer PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
target_link_libraries(ccmath_consumer PRIVATE ccmath::ccmath)

math(EXPR packed_version "${ccmath_VERSION_MAJOR} * 1000000 + ${ccmath_VERSION_MINOR} * 1000 + ${ccmath_VERSION_PATCH}")
target_compile_definitions(ccmath_consumer PRIVATE EXPECTED_CCMATH_VERSION=${packed_version})

enable_testing()
add_test(NAME ccmath_consumer COMMAND ccmath_consumer)

cmake_minimum_required(VERSION 3.20 FATAL_ERROR)

project(ccmath-examples LANGUAGES CXX)

if (NOT TARGET ccmath::ccmath)
    find_package(ccmath CONFIG REQUIRED)
endif ()

add_custom_target(ccmath-example-all)
set_property(TARGET ccmath-example-all PROPERTY FOLDER "examples")

file(GLOB examples CONFIGURE_DEPENDS "src/*.cpp")
foreach (source IN LISTS examples)
    get_filename_component(name "${source}" NAME_WE)
    set(target ccmath-example-${name})
    add_executable(${target} "${source}")
    target_link_libraries(${target} PRIVATE ccmath::ccmath)
    target_include_directories(${target} PRIVATE common .)
    set_target_properties(${target} PROPERTIES CXX_STANDARD 17 FOLDER "examples")
    add_dependencies(ccmath-example-all ${target})
endforeach ()

function(ccmath_enable_module)
    if (CMAKE_VERSION VERSION_LESS 3.28)
        message(FATAL_ERROR "The ccmath module requires CMake 3.28 or newer.")
    endif ()

    if (TARGET ccmath::module)
        return()
    endif ()

    add_library(ccmath_module STATIC)
    add_library(ccmath::module ALIAS ccmath_module)

    target_compile_features(ccmath_module PUBLIC cxx_std_20)
    target_link_libraries(ccmath_module PUBLIC ccmath::ccmath)

    set(interfaces
        "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/ccmath.all.cppm"
        "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/ccmath.cppm"
        "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/ccmath.ext.cppm"
        "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/ccmath.numbers.cppm")

    target_sources(ccmath_module PUBLIC FILE_SET CXX_MODULES
        BASE_DIRS "${CMAKE_CURRENT_FUNCTION_LIST_DIR}"
        FILES ${interfaces})

    get_target_property(definitions ccmath::ccmath INTERFACE_COMPILE_DEFINITIONS)
    if (CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND "CCM_CONFIG_ENABLE_RUNTIME_CPU_DETECTION" IN_LIST definitions
            AND definitions MATCHES "CCMATH_TARGET_SSE2")
        set_source_files_properties(${interfaces} PROPERTIES COMPILE_DEFINITIONS CCMATH_X86_MODULE)
        target_sources(ccmath_module PRIVATE "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/ccmath-x86.cpp")
    endif ()
endfunction()

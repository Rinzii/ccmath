foreach (component IN LISTS ccmath_FIND_COMPONENTS)
    if (ccmath_FIND_REQUIRED_${component})
        set(ccmath_FOUND FALSE)
        set(ccmath_NOT_FOUND_MESSAGE "CCMath has no component named ${component}")
        return()
    endif ()
endforeach ()

include("${CMAKE_CURRENT_LIST_DIR}/ccmath-targets.cmake")

if (CMAKE_CXX_STANDARD MATCHES "^(98|11|14)$")
    message(WARNING "Targets linking CCMath require at least C++17. CMake may raise their language standard.")
endif ()

get_target_property(_ccmath_definitions ccmath::ccmath INTERFACE_COMPILE_DEFINITIONS)
if ("CCM_CONFIG_DISABLE_RUNTIME_BUILTIN_FMA" IN_LIST _ccmath_definitions OR "CCM_CONFIG_DETERMINISTIC" IN_LIST _ccmath_definitions)
    if (CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC" AND NOT CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
        target_compile_options(ccmath::ccmath INTERFACE "$<$<COMPILE_LANGUAGE:CXX>:/clang:-ffp-contract=off>")
    elseif (NOT CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
        target_compile_options(ccmath::ccmath INTERFACE "$<$<COMPILE_LANGUAGE:CXX>:-ffp-contract=off>")
    endif ()
endif ()

if ("CCM_CONFIG_DETERMINISTIC" IN_LIST _ccmath_definitions)
    message(WARNING "CCMath deterministic mode disables runtime SIMD and adds -ffp-contract=off to non-MSVC C++ compilations.")
endif ()

include("${CMAKE_CURRENT_LIST_DIR}/ccmath-arch.cmake")
ccmath_select_arch(ccmath::ccmath)
unset(_ccmath_definitions)

include("${CMAKE_CURRENT_LIST_DIR}/modules/ccmath-module.cmake")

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
if ("CCM_CONFIG_DETERMINISTIC" IN_LIST _ccmath_definitions)
    message(WARNING "CCMath deterministic mode disables runtime SIMD and adds -ffp-contract=off to non-MSVC C++ compilations.")
endif ()

if (_ccmath_definitions MATCHES "CCM_CONFIG_MSVC_ZC_CMATH" AND CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    message(WARNING "This CCMath package adds /Zc:cmath to MSVC C++ targets using CCMath.")
endif ()
unset(_ccmath_definitions)

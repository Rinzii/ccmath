foreach (component IN LISTS ccmath_FIND_COMPONENTS)
    if (ccmath_FIND_REQUIRED_${component})
        set(ccmath_FOUND FALSE)
        set(ccmath_NOT_FOUND_MESSAGE "CCMath has no component named ${component}")
        return()
    endif ()
endforeach ()

include("${CMAKE_CURRENT_LIST_DIR}/ccmath-targets.cmake")

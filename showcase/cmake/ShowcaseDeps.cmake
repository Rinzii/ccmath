include_guard(GLOBAL)

include(FetchContent)

function(ccmath_showcase_fetch_gcem)
    if (NOT CCMATH_SHOWCASE_ENABLE_GCEM OR TARGET showcase::gcem)
        return()
    endif ()

    set(_CCMATH_GCEM_VERSION v1.18.0)
    FetchContent_Declare(
            gcem
            GIT_REPOSITORY https://github.com/kthohr/gcem.git
            GIT_TAG ${_CCMATH_GCEM_VERSION}
            GIT_SHALLOW TRUE
            SOURCE_SUBDIR include
    )
    FetchContent_MakeAvailable(gcem)

    add_library(showcase_gcem INTERFACE)
    add_library(showcase::gcem ALIAS showcase_gcem)
    target_include_directories(showcase_gcem SYSTEM INTERFACE ${gcem_SOURCE_DIR}/include)
endfunction()

function(ccmath_showcase_configure_target TARGET)
    if (NOT TARGET ${TARGET})
        message(FATAL_ERROR "ccmath_showcase_configure_target: ${TARGET} does not exist")
    endif ()

    set(root "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../..")
    target_compile_features(${TARGET} PRIVATE cxx_std_20)
    target_include_directories(${TARGET} PRIVATE "${root}/showcase/common" "${root}/benchmarks" "${root}/tests/shared")

    if (CCMATH_SHOWCASE_ENABLE_GCEM)
        target_link_libraries(${TARGET} PRIVATE showcase::gcem)
        target_compile_definitions(${TARGET} PRIVATE CCMATH_SHOWCASE_HAS_GCEM=1)
    endif ()
endfunction()

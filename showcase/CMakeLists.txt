cmake_minimum_required(VERSION 3.20)

include(cmake/ShowcaseDeps.cmake)
ccmath_showcase_fetch_gcem()
add_subdirectory(performance)

if (CCMATH_SHOWCASE_ENABLE_MPFR AND TARGET ccmath::mpfr_oracle)
    add_subdirectory(accuracy)
endif ()

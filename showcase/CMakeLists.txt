cmake_minimum_required(VERSION 3.18)

include(cmake/ShowcaseDeps.cmake)
ccmath_showcase_fetch_gcem()

if (CCMATH_SHOWCASE_ENABLE_MPFR)
    include(../tests/cmake/FindMpfrGmp.cmake)
endif ()

add_subdirectory(performance)

if (CCMATH_SHOWCASE_ENABLE_MPFR AND CCMATH_MPFR_FOUND)
    include(../tests/cmake/OracleReferences.cmake)
    include(../tests/cmake/GoogleTestDependency.cmake)
    add_subdirectory(accuracy)
endif ()

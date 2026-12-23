include_guard(GLOBAL)

include("${CMAKE_CURRENT_LIST_DIR}/FindMpfrGmp.cmake")
if (NOT TARGET ccmath::mpfr_oracle)
    message(FATAL_ERROR "Numeric comparisons require MPFR and GMP with pkg-config")
endif ()

# The Windows CRT can ignore directed rounding for transcendental functions.
option(CCMATH_FETCH_COREMATH "Fetch CORE-MATH when not installed" ON)
include("${CMAKE_CURRENT_LIST_DIR}/FindCoreMath.cmake")
if (NOT TARGET ccmath::coremath_oracle)
    message(FATAL_ERROR "Set CCMATH_COREMATH_ROOT or enable CCMATH_FETCH_COREMATH for numeric comparisons")
endif ()

if (NOT TARGET ccmath_softfloat)
    add_subdirectory("${CMAKE_CURRENT_LIST_DIR}/softfloat" "${CMAKE_CURRENT_BINARY_DIR}/softfloat" EXCLUDE_FROM_ALL)
endif ()
set(oracle_dir "${CMAKE_CURRENT_LIST_DIR}/../shared/oracle")

add_library(ccmath_gamma_oracle STATIC "${oracle_dir}/gamma.cpp")
target_compile_features(ccmath_gamma_oracle PRIVATE cxx_std_17)
target_link_libraries(ccmath_gamma_oracle PRIVATE PkgConfig::GMP)

add_library(ccmath_oracle_references STATIC "${oracle_dir}/references.cpp")
target_include_directories(ccmath_oracle_references PUBLIC "${oracle_dir}/..")
target_compile_features(ccmath_oracle_references PUBLIC cxx_std_17)
target_link_libraries(ccmath_oracle_references PUBLIC ccmath::mpfr_oracle ccmath::coremath_oracle
        PRIVATE ccmath_gamma_oracle ccmath_softfloat)

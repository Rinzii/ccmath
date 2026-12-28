option(CCMATH_BUILD_EXAMPLES "Build examples" OFF)
option(CCMATH_BUILD_TESTS "Build tests" OFF)
option(CCMATH_BUILD_BENCHMARKS "Build benchmarks" OFF)
option(CCMATH_BUILD_SHOWCASE "Build library comparisons" OFF)
option(CCMATH_BUILD_FUZZING "Build libFuzzer targets" OFF)
option(CCMATH_ENABLE_POW_PROOFS "Provide the ccmath-pow-proofs target" OFF)

if ((CCMATH_ENABLE_MPFR_TESTS OR CCMATH_ENABLE_COREMATH_TESTS) AND NOT CCMATH_BUILD_TESTS)
    message(FATAL_ERROR "Oracle backends require CCMATH_BUILD_TESTS=ON")
endif ()

option(CCMATH_ENABLE_AGGRESSIVE_WARNINGS "Enable additional compiler warnings" OFF)
option(CCMATH_ENABLE_WARNINGS_AS_ERRORS "Treat warnings as errors" OFF)
option(CCMATH_ENABLE_DEBUG_INFO "Enable additional debug information" OFF)
if (CCMATH_ENABLE_AGGRESSIVE_WARNINGS)
    if (CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC" OR MSVC)
        set(ccmath_warnings /W4 /permissive- /we4715 "$<$<BOOL:${CCMATH_ENABLE_WARNINGS_AS_ERRORS}>:/WX>"
                "$<$<BOOL:${CCMATH_ENABLE_DEBUG_INFO}>:/Zi;/analyze>")
    else ()
        set(ccmath_warnings -Wall -Wextra -Wconversion -Wpedantic -Wundef -Wnull-dereference
                -Werror=return-type "$<$<CXX_COMPILER_ID:Clang>:-Wpedantic-macros>"
                "$<$<BOOL:${CCMATH_ENABLE_WARNINGS_AS_ERRORS}>:-Werror>"
                "$<$<BOOL:${CCMATH_ENABLE_DEBUG_INFO}>:-Wwrite-strings;-g3>")
    endif ()
    target_compile_options(ccmath INTERFACE "$<BUILD_INTERFACE:${ccmath_warnings}>")
endif ()

option(CCMATH_ENABLE_SANITIZER_BUILD "Build developer targets with AddressSanitizer" OFF)
if (CCMATH_ENABLE_SANITIZER_BUILD)
    add_compile_options(-fsanitize=address)
    add_link_options(-fsanitize=address)
endif ()

if (CMAKE_VERSION VERSION_GREATER_EQUAL 3.25)
    set(ccmath_system SYSTEM)
endif ()

if (CCMATH_BUILD_BENCHMARKS OR CCMATH_BUILD_SHOWCASE)
    add_subdirectory(thirdparty EXCLUDE_FROM_ALL ${ccmath_system})
endif ()

if (CCMATH_BUILD_EXAMPLES)
    add_subdirectory(examples ${ccmath_system})
endif ()

if (CCMATH_BUILD_BENCHMARKS)
    add_subdirectory(benchmarks ${ccmath_system})
endif ()

if (CCMATH_BUILD_SHOWCASE)
    option(CCMATH_SHOWCASE_ENABLE_GCEM "Enable GCEM comparisons" ON)
    option(CCMATH_SHOWCASE_ENABLE_MPFR "Enable MPFR comparisons" ON)

    if (CCMATH_SHOWCASE_ENABLE_MPFR)
        include(tests/cmake/FindMpfrGmp.cmake)
        if (TARGET ccmath::mpfr_oracle)
            option(CCMATH_FETCH_COREMATH "Fetch CORE-MATH when not installed" ON)
            include(tests/cmake/FindCoreMath.cmake)
            if (NOT TARGET ccmath_softfloat)
                add_subdirectory(tests/cmake/softfloat EXCLUDE_FROM_ALL)
            endif ()
        endif ()
    endif ()
    include(benchmarks/cmake/BenchmarkLLVMLibc.cmake)
    add_subdirectory(showcase ${ccmath_system})
endif ()

if (CCMATH_BUILD_TESTS OR CCMATH_BUILD_FUZZING)
    enable_testing()
endif ()

if (CCMATH_BUILD_TESTS)
    set(ccmath_ctest_directory "${CMAKE_CURRENT_BINARY_DIR}")
    add_subdirectory(tests ${ccmath_system})
endif ()

if (CCMATH_BUILD_FUZZING)
    add_subdirectory(fuzzing ${ccmath_system})

    if (TARGET ccmath-ctest-all)
        add_dependencies(ccmath-ctest-all ccmath-fuzz-all)
    endif ()
endif ()

if (CCMATH_ENABLE_POW_PROOFS)
    add_custom_target(ccmath-pow-proofs
            COMMAND ${CMAKE_COMMAND} -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/proofs/math/power/check.cmake"
            USES_TERMINAL VERBATIM)
endif ()

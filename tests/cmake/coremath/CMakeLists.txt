cmake_minimum_required(VERSION 3.18)
project(ccmath_coremath_oracle LANGUAGES C)

if (NOT CORE_MATH_SOURCE_DIR)
    include(FetchContent)
    find_package(Git 2.25 REQUIRED)
    file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/revision" coremath_revision LIMIT_COUNT 1)
    FetchContent_Declare(coremath_upstream
            DOWNLOAD_COMMAND "${GIT_EXECUTABLE}" init --quiet <SOURCE_DIR>
            COMMAND "${GIT_EXECUTABLE}" -C <SOURCE_DIR> config remote.origin.url https://gitlab.inria.fr/core-math/core-math.git
            COMMAND "${GIT_EXECUTABLE}" -C <SOURCE_DIR> sparse-checkout set --no-cone "/src/binary*/*/*.c" "/src/binary*/*/*.h" "/LICENSE"
            COMMAND "${GIT_EXECUTABLE}" -C <SOURCE_DIR> fetch --depth=1 --filter=blob:none origin "${coremath_revision}"
            COMMAND "${GIT_EXECUTABLE}" -C <SOURCE_DIR> checkout --quiet --detach FETCH_HEAD)
    FetchContent_MakeAvailable(coremath_upstream)
    set(CORE_MATH_SOURCE_DIR "${coremath_upstream_SOURCE_DIR}")
endif ()

add_library(coremath_oracle STATIC)
foreach (op IN ITEMS exp exp2 expm1 log log2 log10 log1p sin cos tan asin acos atan cbrt pow atan2 hypot)
    target_sources(coremath_oracle PRIVATE
            "${CORE_MATH_SOURCE_DIR}/src/binary64/${op}/${op}.c"
            "${CORE_MATH_SOURCE_DIR}/src/binary32/${op}/${op}f.c")
endforeach ()

include(CheckCSourceCompiles)
check_c_source_compiles("#include <float.h>
#if LDBL_MANT_DIG != 64 || LDBL_MAX_EXP != 16384
#error Unsupported extended format
#endif
int main(void) { return 0; }" CORE_MATH_HAS_BINARY80)
if (CORE_MATH_HAS_BINARY80)
    target_sources(coremath_oracle PRIVATE "${CORE_MATH_SOURCE_DIR}/src/binary80/pow/powl.c")
endif ()

# GCC 15 defaults to C23 where glibc math.h defines issignaling. CORE-MATH pow.h redefines it.
set_target_properties(coremath_oracle PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED ON C_EXTENSIONS ON)

target_include_directories(coremath_oracle
        PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
        $<INSTALL_INTERFACE:include>
        PRIVATE
        ${CORE_MATH_SOURCE_DIR}/src/binary64/pow
)

if (CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64)$")
    if (MSVC)
        target_compile_options(coremath_oracle PRIVATE /arch:AVX2)
    else ()
        target_compile_options(coremath_oracle PRIVATE -march=x86-64-v3)
    endif ()
endif ()

if (MSVC)
    target_compile_definitions(coremath_oracle PRIVATE __WIN32__=1)
    target_compile_options(coremath_oracle PRIVATE /O2 /fp:strict)
else ()
    target_compile_options(coremath_oracle PRIVATE -O2 -fno-fast-math -ffp-contract=off)
endif ()

include(GNUInstallDirs)

install(TARGETS coremath_oracle
        EXPORT ccmath_coremath_oracle_targets
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
        INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/crmath.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

install(EXPORT ccmath_coremath_oracle_targets
        FILE ccmath_coremath_oracle_targets.cmake
        NAMESPACE ccmath::
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/ccmath_coremath_oracle
)

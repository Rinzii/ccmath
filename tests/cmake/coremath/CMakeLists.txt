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

# CORE-MATH uses C extensions such as __int128 that cl.exe cannot compile.
# Keep the compiler override local to the oracle's C sources.
if (CMAKE_C_COMPILER_ID STREQUAL "MSVC")
    find_program(CCMATH_CLANG_CL NAMES clang-cl HINTS
            "${CMAKE_GENERATOR_INSTANCE}/VC/Tools/Llvm/x64/bin" "$ENV{VCINSTALLDIR}/Tools/Llvm/x64/bin")
    if (NOT CCMATH_CLANG_CL)
        message(FATAL_ERROR "Install the Visual Studio Clang tools or set CCMATH_COREMATH_ROOT to a prebuilt CORE-MATH installation")
    endif ()
    # Replacing cl.exe also replaces the implicit target selected by
    # its bin directory. clang-cl defaults to the host architecture.
    if (CMAKE_C_COMPILER_ARCHITECTURE_ID STREQUAL "X86")
        target_compile_options(coremath_oracle PRIVATE --target=i686-pc-windows-msvc)
    elseif (CMAKE_C_COMPILER_ARCHITECTURE_ID STREQUAL "ARM64")
        target_compile_options(coremath_oracle PRIVATE --target=aarch64-pc-windows-msvc)
    elseif (CMAKE_C_COMPILER_ARCHITECTURE_ID STREQUAL "x64")
        target_compile_options(coremath_oracle PRIVATE --target=x86_64-pc-windows-msvc)
    endif ()

    if (CMAKE_GENERATOR MATCHES "Visual Studio")
        get_filename_component(clang_dir "${CCMATH_CLANG_CL}" DIRECTORY)
        get_filename_component(clang_exe "${CCMATH_CLANG_CL}" NAME)
        set_target_properties(coremath_oracle PROPERTIES
                VS_GLOBAL_CLToolExe "${clang_exe}" VS_GLOBAL_CLToolPath "${clang_dir}")
    else ()
        string(REPLACE "<CMAKE_C_COMPILER>" "\"${CCMATH_CLANG_CL}\"" CMAKE_C_COMPILE_OBJECT "${CMAKE_C_COMPILE_OBJECT}")
    endif ()
endif ()

target_include_directories(coremath_oracle
        PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
        $<INSTALL_INTERFACE:include>
        PRIVATE
        ${CORE_MATH_SOURCE_DIR}/src/binary64/pow
)

if (NOT MSVC AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64)$")
    target_compile_options(coremath_oracle PRIVATE -march=x86-64-v3)
endif ()

if (MSVC)
    # On Win32 sqrtf is inline in the SDK. The oracle tests positive
    # integer significands for perfect squares. Emit sqrtss for that
    # builtin while keeping strict rounding and its exception flags.
    if (CMAKE_C_COMPILER_ARCHITECTURE_ID STREQUAL "X86")
        set_property(SOURCE "${CORE_MATH_SOURCE_DIR}/src/binary32/pow/powf.c"
                APPEND PROPERTY COMPILE_OPTIONS /clang:-fno-math-errno)
    endif ()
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

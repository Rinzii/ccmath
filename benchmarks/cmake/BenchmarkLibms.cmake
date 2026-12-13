add_library(ccm_bench_libms INTERFACE)
add_library(ccmath::bench_libms ALIAS ccm_bench_libms)
set(references "{\"BOOST\":{\"mode\":\"unavailable\"}}")
if (NOT CCM_BENCHMARK_COMPARISONS)
    return()
endif ()
target_compile_definitions(ccm_bench_libms INTERFACE CCM_BENCHMARK_COMPARISONS=1)
target_link_libraries(ccm_bench_libms INTERFACE ${CMAKE_DL_LIBS})
include(${CMAKE_CURRENT_LIST_DIR}/BenchmarkReferences.cmake)

if (CMAKE_CROSSCOMPILING OR NOT CMAKE_SYSTEM_NAME MATCHES "^(Linux|Darwin)$"
    OR NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|aarch64|arm64)$")
    message(STATUS "OpenLibm and AOCL-LibM benchmarks are unavailable on this target")
    return()
endif ()

include(ExternalProject)

function(ccm_bench_stage_libm provider filename library)
    string(TOUPPER "${provider}" upper)
    set(directory "${CMAKE_CURRENT_BINARY_DIR}/libms/${provider}/lib")
    foreach(input IN ITEMS "${library}" ${ARGN})
        if (NOT IS_ABSOLUTE "${input}" OR NOT EXISTS "${input}" OR IS_DIRECTORY "${input}")
            message(FATAL_ERROR "Expected an absolute shared library path for ${provider}: ${input}")
        endif ()

        file(READ "${input}" identification LIMIT 7 HEX)
        file(READ "${input}" elf_type OFFSET 16 LIMIT 4 HEX)
        if (NOT identification STREQUAL "7f454c46020101" OR NOT elf_type STREQUAL "03003e00")
            message(FATAL_ERROR "Expected an x86-64 Linux ELF shared library: ${input}")
        endif ()

        if (input STREQUAL library)
            set(staged "${filename}")
        else ()
            get_filename_component(staged "${input}" NAME)
        endif ()
        configure_file("${input}" "${directory}/${staged}" COPYONLY)
    endforeach ()

    target_compile_definitions(ccm_bench_libms INTERFACE "CCM_BENCH_${upper}_PATH=\"${directory}/${filename}\"")
endfunction()

function(ccm_bench_add_libm provider repository revision hash source_epoch upstream_target library notices)
    string(TOUPPER "${provider}" upper)
    set(CCMATH_BENCH_${upper}_REVISION "${revision}" CACHE INTERNAL "Benchmark library source revision")
    set(CCMATH_BENCH_${upper}_ARCHIVE_SHA256 "${hash}" CACHE INTERNAL "Benchmark library source archive digest")
    set(prefix "${CMAKE_CURRENT_BINARY_DIR}/libms/${provider}")
    set(directory "${prefix}/lib")
    set(path "${directory}/${CMAKE_SHARED_LIBRARY_PREFIX}${library}${CMAKE_SHARED_LIBRARY_SUFFIX}")
    list(TRANSFORM notices PREPEND "<SOURCE_DIR>/")
    set(options -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=ON
        "-DCMAKE_C_COMPILER=${CMAKE_C_COMPILER}" "-DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}"
        "-DCMAKE_LIBRARY_OUTPUT_DIRECTORY=${directory}" "-DCMAKE_LIBRARY_OUTPUT_DIRECTORY_RELEASE=${directory}"
        -DCMAKE_EXPORT_COMPILE_COMMANDS=ON)
    if (CMAKE_SYSTEM_NAME STREQUAL "Linux")
        list(APPEND options "-DCMAKE_SHARED_LINKER_FLAGS=-Wl,-Bsymbolic-functions")
    elseif (APPLE)
        list(APPEND options "-DCMAKE_OSX_SYSROOT=${CMAKE_OSX_SYSROOT}"
            "-DCMAKE_OSX_DEPLOYMENT_TARGET=${CMAKE_OSX_DEPLOYMENT_TARGET}")
    endif ()
    ExternalProject_Add(ccm_bench_${provider}
        PREFIX "${prefix}"
        URL "https://codeload.github.com/${repository}/tar.gz/${revision}"
        URL_HASH "SHA256=${hash}"
        DOWNLOAD_EXTRACT_TIMESTAMP FALSE
        CONFIGURE_COMMAND "${CMAKE_COMMAND}" -E env "SOURCE_DATE_EPOCH=${source_epoch}"
            "${CMAKE_COMMAND}" -S <SOURCE_DIR> -B <BINARY_DIR> -G "${CMAKE_GENERATOR}"
            "-DCMAKE_MAKE_PROGRAM=${CMAKE_MAKE_PROGRAM}" ${options} ${ARGN}
        BUILD_COMMAND "${CMAKE_COMMAND}" -E env "SOURCE_DATE_EPOCH=${source_epoch}"
            "${CMAKE_COMMAND}" --build <BINARY_DIR> --config Release --parallel --target "${upstream_target}"
        BUILD_BYPRODUCTS "${path}"
        INSTALL_COMMAND "${CMAKE_COMMAND}" -E copy_if_different ${notices} "${directory}/"
        EXCLUDE_FROM_ALL TRUE)
    add_dependencies(ccm_bench_libms ccm_bench_${provider})
    target_compile_definitions(ccm_bench_libms INTERFACE "CCM_BENCH_${upper}_PATH=\"${path}\"")
endfunction()

enable_language(C)
set(CCMATH_BENCH_LIBM_C_COMPILER "${CMAKE_C_COMPILER}" CACHE INTERNAL "Benchmark library C compiler")
set(CCMATH_BENCH_LIBM_C_COMPILER_VERSION "${CMAKE_C_COMPILER_ID} ${CMAKE_C_COMPILER_VERSION}" CACHE INTERNAL "Benchmark library C compiler version")
ccm_bench_add_libm(openlibm JuliaMath/openlibm
    5fe399749f9276eaa0b8403e507470da05cbbb3f
    91a8e0b21c3f2188d01a1dd57454673a1a6f2230be7e5d235e5d4878dee9424f
    1788337120 openlibm openlibm "LICENSE.md")

if (CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64)$")
    set(CCMATH_BENCH_ARM_LIBM_REVISION "4be260a5117480382690c6d8c300bc784e927d76" CACHE INTERNAL "Benchmark library source revision")
    set(CCMATH_BENCH_ARM_LIBM_ARCHIVE_SHA256 "fa645b8c252ba7cfebb6a8b59b643ce726130115df31a62376e4aedd7ec33d96" CACHE INTERNAL "Benchmark library source archive digest")
    set(arm_prefix "${CMAKE_CURRENT_BINARY_DIR}/libms/arm_libm")
    set(arm_library "${arm_prefix}/lib/libccm_bench_arm_libm.so")
    ExternalProject_Add(ccm_bench_arm_libm
        PREFIX "${arm_prefix}"
        URL "https://codeload.github.com/ARM-software/optimized-routines/tar.gz/${CCMATH_BENCH_ARM_LIBM_REVISION}"
        URL_HASH "SHA256=${CCMATH_BENCH_ARM_LIBM_ARCHIVE_SHA256}"
        DOWNLOAD_EXTRACT_TIMESTAMP FALSE
        BUILD_IN_SOURCE TRUE
        CONFIGURE_COMMAND ""
        BUILD_COMMAND "${CMAKE_COMMAND}" "-Dcompiler=${CMAKE_C_COMPILER}" "-Dlibrary=${arm_library}"
            -P "${CMAKE_CURRENT_LIST_DIR}/BuildArmMath.cmake"
        BUILD_BYPRODUCTS "${arm_library}" "${arm_prefix}/lib/LICENSE"
        INSTALL_COMMAND ""
        EXCLUDE_FROM_ALL TRUE)
    ExternalProject_Add_StepDependencies(ccm_bench_arm_libm build "${CMAKE_CURRENT_LIST_DIR}/BuildArmMath.cmake")
    add_dependencies(ccm_bench_libms ccm_bench_arm_libm)
    target_compile_definitions(ccm_bench_libms INTERFACE "CCM_BENCH_ARM_LIBM_PATH=\"${arm_library}\"")
endif ()

if (CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64)$")
    set(CCM_BENCH_INTEL_LIBM "" CACHE FILEPATH "Intel compiler runtime libimf.so, with libintlc.so.5 alongside it")
    set(CCM_BENCH_LLVM_LIBC "" CACHE FILEPATH "LLVM libc benchmark math shared library override")
    set(CCM_BENCH_CORE_MATH "" CACHE FILEPATH "CORE-MATH benchmark shared library override")
    if (CCM_BENCH_INTEL_LIBM)
        get_filename_component(intel_directory "${CCM_BENCH_INTEL_LIBM}" DIRECTORY)
        ccm_bench_stage_libm(intel_libm libimf.so "${CCM_BENCH_INTEL_LIBM}" "${intel_directory}/libintlc.so.5")
        target_compile_definitions(ccm_bench_libms INTERFACE
            "CCM_BENCH_INTEL_RUNTIME_PATH=\"${CMAKE_CURRENT_BINARY_DIR}/libms/intel_libm/lib/libintlc.so.5\"")
    endif ()

    if (CCM_BENCH_LLVM_LIBC)
        ccm_bench_stage_libm(llvm_libc libccm_bench_llvm_libc.so "${CCM_BENCH_LLVM_LIBC}")
    else ()
        include(${CMAKE_CURRENT_LIST_DIR}/BenchmarkLLVMLibc.cmake)
        if (TARGET ccm_bench_llvm_libc)
            add_dependencies(ccm_bench_libms ccm_bench_llvm_libc)
            target_compile_definitions(ccm_bench_libms INTERFACE "CCM_BENCH_LLVM_LIBC_PATH=\"${CCM_BENCH_LLVM_LIBC_BUILT_PATH}\"")
        endif ()
    endif ()

    if (CCM_BENCH_CORE_MATH)
        ccm_bench_stage_libm(core_math libccm_bench_core_math.so "${CCM_BENCH_CORE_MATH}")
    else ()
        include(${CMAKE_CURRENT_LIST_DIR}/BenchmarkCoreMath.cmake)
        if (TARGET ccm_bench_core_math)
            add_dependencies(ccm_bench_libms ccm_bench_core_math)
            target_compile_definitions(ccm_bench_libms INTERFACE "CCM_BENCH_CORE_MATH_PATH=\"${CCM_BENCH_CORE_MATH_BUILT_PATH}\"")
        endif ()
    endif ()

    find_program(CCM_BENCH_MAKE NAMES gmake make REQUIRED)
    set(musl_prefix "${CMAKE_CURRENT_BINARY_DIR}/libms/musl")
    set(musl_library "${musl_prefix}/lib/libccm_bench_musl.so")
    ExternalProject_Add(ccm_bench_musl
        PREFIX "${musl_prefix}"
        URL
            "https://distfiles.alpinelinux.org/distfiles/v3.21/musl-1.2.5.tar.gz"
            "https://musl.libc.org/releases/musl-1.2.5.tar.gz"
        URL_HASH SHA256=a9a118bbe84d8764da0ea0d28b3ab3fae8477fc7e4085d90102b8596fc7c75e4
        DOWNLOAD_EXTRACT_TIMESTAMP FALSE
        BUILD_IN_SOURCE TRUE
        CONFIGURE_COMMAND ""
        BUILD_COMMAND "${CMAKE_COMMAND}" "-Dmake=${CCM_BENCH_MAKE}" "-Dcompiler=${CMAKE_C_COMPILER}"
            "-Dlibrary=${musl_library}" -P "${CMAKE_CURRENT_LIST_DIR}/BuildMuslMath.cmake"
        BUILD_BYPRODUCTS "${musl_library}" "${musl_prefix}/lib/COPYRIGHT"
        INSTALL_COMMAND ""
        EXCLUDE_FROM_ALL TRUE)
    ExternalProject_Add_StepDependencies(ccm_bench_musl build "${CMAKE_CURRENT_LIST_DIR}/BuildMuslMath.cmake")
    add_dependencies(ccm_bench_libms ccm_bench_musl)
    target_compile_definitions(ccm_bench_libms INTERFACE "CCM_BENCH_MUSL_PATH=\"${musl_library}\"")

    include(CheckCXXSourceCompiles)
    check_cxx_source_compiles("#include <features.h>
        #ifndef __GLIBC__
        #error AOCL-LibM requires glibc
        #endif
        int main() { return !(__builtin_cpu_supports(\"avx2\") && __builtin_cpu_supports(\"fma\")); }"
        CCM_BENCH_CAN_BUILD_AOCL)
    if (CCM_BENCH_CAN_BUILD_AOCL)
        ccm_bench_add_libm(aocl amd/aocl-libm-ose
            155b5ab00879dd0d4fcf89aa602415ced5546218
            fb1b7fdd24998f64a363840e564faae92298eafca1266f08a73a296f600da0dc
            1794372075 libm_shared alm "LICENSE;NOTICES" -DALM_STATIC_DISPATCH=AVX2 -DLIBM_ENABLE_AVX512=OFF -DCMAKE_C_STANDARD_LIBRARIES=-lm)
        return()
    endif ()
endif ()

message(STATUS "AOCL-LibM benchmarks require a native glibc x86-64 target with AVX2 and FMA")

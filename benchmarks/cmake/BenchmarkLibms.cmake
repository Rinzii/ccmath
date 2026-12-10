add_library(ccm_bench_libms INTERFACE)
add_library(ccmath::bench_libms ALIAS ccm_bench_libms)
set(references "{\"BOOST\":{\"mode\":\"unavailable\"},\"GCEM\":{\"mode\":\"unavailable\"}}")
if (NOT CCM_BENCHMARK_COMPARISONS)
    return()
endif ()
target_compile_definitions(ccm_bench_libms INTERFACE CCM_BENCHMARK_COMPARISONS=1)
target_link_libraries(ccm_bench_libms INTERFACE ccmath::mpfr_oracle ${CMAKE_DL_LIBS})
include(${CMAKE_CURRENT_LIST_DIR}/BenchmarkReferences.cmake)

if (CMAKE_CROSSCOMPILING OR NOT CMAKE_SYSTEM_NAME MATCHES "^(Linux|Darwin)$"
    OR NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|aarch64|arm64)$")
    message(STATUS "OpenLibm and AOCL-LibM benchmarks are unavailable on this target")
    return()
endif ()

include(ExternalProject)
function(ccm_bench_add_libm provider repository revision hash source_epoch upstream_target library)
    string(TOUPPER "${provider}" upper)
    set(CCMATH_BENCH_${upper}_REVISION "${revision}" CACHE INTERNAL "Benchmark library source revision")
    set(CCMATH_BENCH_${upper}_ARCHIVE_SHA256 "${hash}" CACHE INTERNAL "Benchmark library source archive digest")
    set(prefix "${CMAKE_CURRENT_BINARY_DIR}/libms/${provider}")
    set(directory "${prefix}/lib")
    set(path "${directory}/${CMAKE_SHARED_LIBRARY_PREFIX}${library}${CMAKE_SHARED_LIBRARY_SUFFIX}")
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
        INSTALL_COMMAND ""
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
    1788337120 openlibm openlibm)

if (CODSPEED_MODE AND NOT CODSPEED_MODE STREQUAL "off")
    message(STATUS "AOCL-LibM benchmarks run only in native builds. The CodSpeed ${CODSPEED_MODE} build omits the AVX2/FMA library.")
    return()
endif ()

if (CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64)$")
    include(CheckCXXSourceRuns)
    check_cxx_source_runs("#include <features.h>
        #ifndef __GLIBC__
        #error AOCL-LibM requires glibc
        #endif
        int main() { return !(__builtin_cpu_supports(\"avx2\") && __builtin_cpu_supports(\"fma\")); }"
        CCM_BENCH_CAN_RUN_AOCL)
    if (CCM_BENCH_CAN_RUN_AOCL)
        ccm_bench_add_libm(aocl amd/aocl-libm-ose
            155b5ab00879dd0d4fcf89aa602415ced5546218
            fb1b7fdd24998f64a363840e564faae92298eafca1266f08a73a296f600da0dc
            1794372075 libm_shared alm -DALM_STATIC_DISPATCH=AVX2 -DLIBM_ENABLE_AVX512=OFF -DCMAKE_C_STANDARD_LIBRARIES=-lm)
        return()
    endif ()
endif ()

message(STATUS "AOCL-LibM benchmarks require a native glibc x86-64 target with AVX2 and FMA")

if (TARGET ccm_bench_llvm_libm OR CMAKE_CROSSCOMPILING OR NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    return()
endif ()

if (CMAKE_SYSTEM_PROCESSOR STREQUAL "aarch64" OR CMAKE_SYSTEM_PROCESSOR STREQUAL "arm64")
    set(llvm_libc_arch arm64)
    set(llvm_libc_archive https://ports.ubuntu.com/ubuntu-ports)
    set(llvm_libc_sha256 70c2265afa4e4efd565c8ec93966bab303ceea142bbd7998a65acbd9efec39de)
elseif (CMAKE_SYSTEM_PROCESSOR STREQUAL "x86_64" OR CMAKE_SYSTEM_PROCESSOR STREQUAL "AMD64")
    set(llvm_libc_arch amd64)
    set(llvm_libc_archive https://archive.ubuntu.com/ubuntu)
    set(llvm_libc_sha256 9b713b7194ba949c5c5ce49f7ae49e4efff267d7b3c5a098582f7fba51cfa2a4)
else ()
    return()
endif ()

set(CCM_BENCH_LLVM_LIBC "" CACHE FILEPATH "LLVM libc benchmark math shared library override")
find_program(CCM_BENCH_LLD NAMES ld.lld)
if (NOT CCM_BENCH_LLVM_LIBC AND NOT CCM_BENCH_LLD)
    message(STATUS "LLVM libc benchmarks require ld.lld to expose the overlay's math symbols")
    return()
endif ()

add_library(ccm_bench_llvm_libm INTERFACE)
target_compile_definitions(ccm_bench_llvm_libm INTERFACE CCM_BENCHMARK_COMPARISONS=1)
target_link_libraries(ccm_bench_llvm_libm INTERFACE ${CMAKE_DL_LIBS})
if (CCM_BENCH_LLVM_LIBC)
    include(${CMAKE_CURRENT_LIST_DIR}/BenchmarkStageLibm.cmake)
    ccm_bench_stage_libm(ccm_bench_llvm_libm llvm_libc libccm_bench_llvm_libc.so "${CCM_BENCH_LLVM_LIBC}")
    return()
endif ()

enable_language(C)
include(ExternalProject)
set(CCMATH_BENCH_LLVM_LIBC_REVISION "20.1.2-0ubuntu1~24.04.3" CACHE INTERNAL "LLVM libc package version")
set(CCMATH_BENCH_LLVM_LIBC_ARCHIVE_SHA256 "${llvm_libc_sha256}" CACHE INTERNAL "LLVM libc binary package digest")
get_filename_component(llvm_libc_linker_directory "${CCM_BENCH_LLD}" DIRECTORY)
set(llvm_libc_prefix "${CMAKE_CURRENT_BINARY_DIR}/libms/llvm_libc")
set(llvm_libc_directory "${llvm_libc_prefix}/lib")
set(CCM_BENCH_LLVM_LIBC_BUILT_PATH "${llvm_libc_directory}/libccm_bench_llvm_libc.so")

set(llvm_libc_all_precisions ceil copysign fabs fdim floor fmax fmin fmod frexp ilogb ldexp logb modf
    nan nearbyint nextafter nextdown nexttoward nextup remainder remquo rint round scalbln scalbn sqrt trunc)
set(llvm_libc_symbols acosf asinf atanf)
foreach (op IN LISTS llvm_libc_all_precisions)
    list(APPEND llvm_libc_symbols "${op}" "${op}f" "${op}l")
endforeach ()

foreach (op IN ITEMS atan2 cbrt cos exp exp2 expm1 fma hypot log log10 log1p log2 pow sin tan)
    list(APPEND llvm_libc_symbols "${op}" "${op}f")
endforeach ()

set(llvm_libc_exports)
foreach (symbol IN LISTS llvm_libc_symbols)
    list(APPEND llvm_libc_exports "-Wl,-u,${symbol},--defsym,ccm_llvm_${symbol}=${symbol}")
endforeach ()

ExternalProject_Add(ccm_bench_llvm_libc
    PREFIX "${llvm_libc_prefix}"
    URL "${llvm_libc_archive}/pool/universe/l/llvm-toolchain-20/libllvmlibc-20-dev_${CCMATH_BENCH_LLVM_LIBC_REVISION}_${llvm_libc_arch}.deb"
    URL_HASH "SHA256=${CCMATH_BENCH_LLVM_LIBC_ARCHIVE_SHA256}"
    DOWNLOAD_NO_EXTRACT TRUE
    CONFIGURE_COMMAND ""
    BUILD_COMMAND "${CMAKE_COMMAND}" -E tar xf <DOWNLOADED_FILE>
        COMMAND "${CMAKE_COMMAND}" -E tar xf data.tar.zst
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${llvm_libc_directory}"
        COMMAND "${CMAKE_C_COMPILER}" "-B${llvm_libc_linker_directory}" -fuse-ld=lld -shared -nostdlib
            -Wl,-z,defs,-Bsymbolic-functions ${llvm_libc_exports} usr/lib/llvm-20/lib/libllvmlibc.a -lgcc -lc
            -o "${CCM_BENCH_LLVM_LIBC_BUILT_PATH}"
        COMMAND "${CMAKE_COMMAND}" -E copy usr/share/doc/libllvmlibc-20-dev/copyright "${llvm_libc_directory}/COPYRIGHT"
    BUILD_BYPRODUCTS "${CCM_BENCH_LLVM_LIBC_BUILT_PATH}" "${llvm_libc_directory}/COPYRIGHT"
    INSTALL_COMMAND ""
    EXCLUDE_FROM_ALL TRUE
)

add_dependencies(ccm_bench_llvm_libm ccm_bench_llvm_libc)
target_compile_definitions(ccm_bench_llvm_libm INTERFACE "CCM_BENCH_LLVM_LIBC_PATH=\"${CCM_BENCH_LLVM_LIBC_BUILT_PATH}\"")

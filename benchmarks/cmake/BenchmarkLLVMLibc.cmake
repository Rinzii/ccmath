find_program(CCM_BENCH_LLD NAMES ld.lld)
if (NOT CCM_BENCH_LLD)
    message(STATUS "LLVM libc benchmarks require ld.lld to expose the overlay's math symbols")
    return()
endif ()

include(ExternalProject)
get_filename_component(llvm_libc_linker_directory "${CCM_BENCH_LLD}" DIRECTORY)
set(llvm_libc_prefix "${CMAKE_CURRENT_BINARY_DIR}/libms/llvm_libc")
set(llvm_libc_directory "${llvm_libc_prefix}/lib")
set(CCM_BENCH_LLVM_LIBC_BUILT_PATH "${llvm_libc_directory}/libccm_bench_llvm_libc.so")

set(llvm_libc_exports)
foreach (symbol cos cosf pow powf sin sinf sqrt sqrtf)
    list(APPEND llvm_libc_exports "-Wl,-u,${symbol},--defsym,ccm_llvm_${symbol}=${symbol}")
endforeach ()

ExternalProject_Add(ccm_bench_llvm_libc
    PREFIX "${llvm_libc_prefix}"
    URL "https://archive.ubuntu.com/ubuntu/pool/universe/l/llvm-toolchain-20/libllvmlibc-20-dev_20.1.2-0ubuntu1~24.04.3_amd64.deb"
    URL_HASH SHA256=9b713b7194ba949c5c5ce49f7ae49e4efff267d7b3c5a098582f7fba51cfa2a4
    DOWNLOAD_NO_EXTRACT TRUE
    CONFIGURE_COMMAND ""
    BUILD_COMMAND "${CMAKE_COMMAND}" -E tar xf <DOWNLOADED_FILE>
        COMMAND "${CMAKE_COMMAND}" -E tar xf data.tar.zst
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${llvm_libc_directory}"
        COMMAND "${CMAKE_C_COMPILER}" "-B${llvm_libc_linker_directory}" -fuse-ld=lld -shared -nostdlib
            -Wl,-z,defs,-Bsymbolic-functions ${llvm_libc_exports} usr/lib/llvm-20/lib/libllvmlibc.a -lc
            -o "${CCM_BENCH_LLVM_LIBC_BUILT_PATH}"
        COMMAND "${CMAKE_COMMAND}" -E copy usr/share/doc/libllvmlibc-20-dev/copyright "${llvm_libc_directory}/COPYRIGHT"
    BUILD_BYPRODUCTS "${CCM_BENCH_LLVM_LIBC_BUILT_PATH}"
    INSTALL_COMMAND ""
    EXCLUDE_FROM_ALL TRUE
)

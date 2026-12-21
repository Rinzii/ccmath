include(FetchContent)

set(CCMATH_BENCH_CORE_MATH_REVISION "1.2.0" CACHE INTERNAL "CORE-MATH source package version")
set(CCMATH_BENCH_CORE_MATH_ARCHIVE_SHA256 "927242463f249323f946e94f4b196f26033f11854486c892e7c3dc32c56466c9" CACHE INTERNAL "Benchmark library source archive digest")
FetchContent_Declare(ccm_bench_core_math_source
    URL "https://static.crates.io/crates/core-math-sys/core-math-sys-${CCMATH_BENCH_CORE_MATH_REVISION}.crate"
    URL_HASH "SHA256=${CCMATH_BENCH_CORE_MATH_ARCHIVE_SHA256}"
    DOWNLOAD_NAME "core-math-sys-${CCMATH_BENCH_CORE_MATH_REVISION}.tar.gz"
    DOWNLOAD_EXTRACT_TIMESTAMP FALSE
)
FetchContent_MakeAvailable(ccm_bench_core_math_source)

set(core_math_vendor "${ccm_bench_core_math_source_SOURCE_DIR}/vendor")
set(core_math_src "${core_math_vendor}/src")
set(core_math_directory "${CMAKE_CURRENT_BINARY_DIR}/libms/core_math/lib")
set(core_math_sources)
foreach (op IN ITEMS acos asin atan atan2 cbrt cos exp exp2 expm1 hypot lgamma log log10 log1p log2 pow sin tan tgamma)
    list(APPEND core_math_sources "${core_math_src}/binary32/${op}/${op}f.c" "${core_math_src}/binary64/${op}/${op}.c")
endforeach ()

set(core_math_headers binary64/atan2/tint.h binary64/log/dint.h binary64/log10/dint.h binary64/log1p/dint.h
    binary64/pow/pow.h binary64/pow/dint.h binary64/pow/qint.h)
include(CheckCSourceCompiles)
check_c_source_compiles("#include <float.h>
    _Static_assert(LDBL_MANT_DIG == 64 && LDBL_MAX_EXP == 16384, \"requires binary80\");
    int main(void) { return 0; }" CCM_BENCH_CORE_MATH_BINARY80)
if (CCM_BENCH_CORE_MATH_BINARY80)
    foreach (op IN ITEMS atan2 cbrt exp exp2 hypot log2 pow)
        list(APPEND core_math_sources "${core_math_src}/binary80/${op}/${op}l.c")
    endforeach ()

    list(APPEND core_math_headers binary80/exp/tint.h binary80/pow/qint.h)
endif ()

add_library(ccm_bench_core_math SHARED EXCLUDE_FROM_ALL ${core_math_sources})
set_target_properties(ccm_bench_core_math PROPERTIES
    C_STANDARD 17
    C_STANDARD_REQUIRED ON
    LIBRARY_OUTPUT_DIRECTORY "${core_math_directory}"
    LIBRARY_OUTPUT_DIRECTORY_RELEASE "${core_math_directory}"
)
target_compile_options(ccm_bench_core_math PRIVATE -O3 -fno-fast-math -frounding-math -ffp-contract=off)
target_link_libraries(ccm_bench_core_math PRIVATE m)

list(TRANSFORM core_math_headers PREPEND "${core_math_src}/")
file(READ "${core_math_vendor}/LICENSE" core_math_notices)
foreach (source IN LISTS core_math_sources core_math_headers)
    file(READ "${source}" contents LIMIT 4096)
    string(FIND "${contents}" "*/" end)
    if (end LESS 0)
        message(FATAL_ERROR "CORE-MATH source notice is missing: ${source}")
    endif ()

    string(SUBSTRING "${contents}" 0 ${end} notice)
    file(RELATIVE_PATH relative_source "${core_math_vendor}" "${source}")
    string(APPEND core_math_notices "\n${relative_source}\n${notice}*/\n")
endforeach ()

file(GENERATE OUTPUT "${core_math_directory}/COPYRIGHT" CONTENT "${core_math_notices}")
set(CCM_BENCH_CORE_MATH_BUILT_PATH "${core_math_directory}/${CMAKE_SHARED_LIBRARY_PREFIX}ccm_bench_core_math${CMAKE_SHARED_LIBRARY_SUFFIX}")

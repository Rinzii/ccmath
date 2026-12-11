include(FetchContent)

FetchContent_Declare(ccm_bench_core_math_source
    URL "https://static.crates.io/crates/core-math-sys/core-math-sys-1.2.0.crate"
    URL_HASH SHA256=927242463f249323f946e94f4b196f26033f11854486c892e7c3dc32c56466c9
    DOWNLOAD_NAME "core-math-sys-1.2.0.tar.gz"
    DOWNLOAD_EXTRACT_TIMESTAMP FALSE
)
FetchContent_MakeAvailable(ccm_bench_core_math_source)

set(core_math_vendor "${ccm_bench_core_math_source_SOURCE_DIR}/vendor")
set(core_math_src "${core_math_vendor}/src")
set(core_math_directory "${CMAKE_CURRENT_BINARY_DIR}/libms/core_math/lib")
set(core_math_sources
    "${core_math_src}/binary32/cos/cosf.c"
    "${core_math_src}/binary32/pow/powf.c"
    "${core_math_src}/binary32/sin/sinf.c"
    "${core_math_src}/binary64/cos/cos.c"
    "${core_math_src}/binary64/pow/pow.c"
    "${core_math_src}/binary64/sin/sin.c"
)
add_library(ccm_bench_core_math SHARED EXCLUDE_FROM_ALL ${core_math_sources})
set_target_properties(ccm_bench_core_math PROPERTIES
    C_STANDARD 17
    C_STANDARD_REQUIRED ON
    LIBRARY_OUTPUT_DIRECTORY "${core_math_directory}"
    LIBRARY_OUTPUT_DIRECTORY_RELEASE "${core_math_directory}"
)
target_compile_options(ccm_bench_core_math PRIVATE -O3 -fno-fast-math -frounding-math -ffp-contract=off)
target_link_libraries(ccm_bench_core_math PRIVATE m)

file(READ "${core_math_vendor}/LICENSE" core_math_notices)
foreach (source IN LISTS core_math_sources ITEMS
    "${core_math_src}/binary64/pow/pow.h"
    "${core_math_src}/binary64/pow/dint.h"
    "${core_math_src}/binary64/pow/qint.h"
)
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

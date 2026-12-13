if (CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT CMAKE_CROSSCOMPILING AND
        CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|aarch64|arm64)$" AND NOT TARGET ccm_bench_llvm_libm)
    include("${CMAKE_SOURCE_DIR}/benchmarks/cmake/BenchmarkLLVMLibc.cmake")
endif ()

function(ccmath_add_showcase_bench TARGET SOURCE)
    add_executable(${TARGET} ${SOURCE})
    target_link_libraries(${TARGET} PRIVATE ccmath::ccmath benchmark::benchmark)
    if (TARGET ccm_bench_llvm_libm)
        target_link_libraries(${TARGET} PRIVATE ccm_bench_llvm_libm)
    elseif (CMAKE_SYSTEM_NAME STREQUAL "Linux")
        target_compile_definitions(${TARGET} PRIVATE CCM_BENCHMARK_COMPARISONS=1)
        target_link_libraries(${TARGET} PRIVATE ${CMAKE_DL_LIBS})
    endif ()
    ccmath_showcase_configure_target(${TARGET})
endfunction()

ccmath_add_showcase_bench(showcase_bench_sqrt sqrt.bench.cpp)
ccmath_add_showcase_bench(showcase_bench_sin sin.bench.cpp)

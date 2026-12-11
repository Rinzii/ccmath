find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(CCM_BENCHMARK_FUNCTION "" CACHE STRING "Fully qualified public function to benchmark, or empty for all functions")
set(corpus_dir "${CMAKE_CURRENT_BINARY_DIR}/corpus")
set(generated_dir "${CMAKE_CURRENT_BINARY_DIR}/generated")
set(families_dir "${CMAKE_CURRENT_SOURCE_DIR}/families")
if (DEFINED CCM_PR_FAMILIES_DIR)
    set(families_dir "${CCM_PR_FAMILIES_DIR}")
endif ()
file(GLOB descriptors "${families_dir}/*.json")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
        prepare_corpus.py registry.py hard_inputs.py native_kernels.py header_kernels.py
        corpus.json platform.cpp "${families_dir}" ${descriptors})

set(compilers AppleClang Clang GNU IntelLLVM)
if (MSVC OR NOT CMAKE_CXX_COMPILER_ID IN_LIST compilers OR CMAKE_CROSSCOMPILING)
    message(FATAL_ERROR "The native benchmark campaign requires a native GCC, Clang, or Intel LLVM build with GNU-style flags")
endif ()

try_run(platform_status platform_compiled "${CMAKE_CURRENT_BINARY_DIR}/probe" "${CMAKE_CURRENT_SOURCE_DIR}/platform.cpp"
        RUN_OUTPUT_VARIABLE platform_json)
if (NOT platform_compiled OR NOT platform_status EQUAL 0)
    message(FATAL_ERROR "Could not determine the benchmark target's native number formats")
endif ()
execute_process(
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/prepare_corpus.py"
                "${corpus_dir}" "${generated_dir}" "${platform_json}" "${CCM_BENCHMARK_COMPARISONS}"
                "${CCM_BENCHMARK_FUNCTION}" "${families_dir}" "${CCM_PR_CASES}" "${CCM_BENCHMARK_GCEM}"
        OUTPUT_VARIABLE families OUTPUT_STRIP_TRAILING_WHITESPACE
        COMMAND_ERROR_IS_FATAL ANY)

set(kernels)
foreach (family IN LISTS families)
    list(APPEND kernels "${generated_dir}/${family}.cpp")
endforeach ()

add_executable(ccm_benchmark_standard EXCLUDE_FROM_ALL harness.cpp kernels.cpp ${kernels})
target_compile_features(ccm_benchmark_standard PRIVATE cxx_std_20)
target_link_libraries(ccm_benchmark_standard PRIVATE ccmath::ccmath benchmark::benchmark)
if (CCM_BENCHMARK_COMPARISONS)
    target_link_libraries(ccm_benchmark_standard PRIVATE ccmath::bench_libms)
endif ()
target_include_directories(ccm_benchmark_standard PRIVATE "${CCMATH_BENCH_ROOT}" "${CMAKE_CURRENT_SOURCE_DIR}" "${generated_dir}")
target_compile_definitions(ccm_benchmark_standard PRIVATE CCM_STANDARD_CORPUS_DIRECTORY="${corpus_dir}")
target_compile_options(ccm_benchmark_standard PRIVATE -fno-lto -fno-fast-math -ffp-contract=off)
target_link_options(ccm_benchmark_standard PRIVATE -fno-lto)
set_target_properties(ccm_benchmark_standard PROPERTIES
        INTERPROCEDURAL_OPTIMIZATION OFF
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/..")
if (CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    set_source_files_properties(${kernels} PROPERTIES COMPILE_OPTIONS "-fno-tree-vectorize;-fno-tree-slp-vectorize;-Wno-deprecated-declarations")
else ()
    set_source_files_properties(${kernels} PROPERTIES COMPILE_OPTIONS "-fno-vectorize;-fno-slp-vectorize;-Wno-deprecated-declarations")
endif ()

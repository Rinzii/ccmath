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
        corpus.json platform.cpp fp_constants.hpp "${families_dir}" ${descriptors})

set(compilers AppleClang Clang GNU IntelLLVM MSVC)
if (NOT CMAKE_CXX_COMPILER_ID IN_LIST compilers OR CMAKE_CROSSCOMPILING)
    message(FATAL_ERROR "The benchmark campaign requires a native compiler")
endif ()

if (MSVC AND (NOT CCM_BENCH_SUITE OR CCM_BENCHMARK_COMPARISONS))
    message(FATAL_ERROR "MSVC requires CCM_BENCH_SUITE=ON and CCM_BENCHMARK_COMPARISONS=OFF")
endif ()

if (CCM_BENCH_SUITE)
    if (CCMATH_ENABLE_DETERMINISTIC OR CCMATH_DISABLE_RUNTIME_SIMD)
        message(FATAL_ERROR "Use the default library configuration for the suite. Each target selects its own mode.")
    endif ()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS suite_kernels.py suite_inputs.py
        ../../campaign/paired_profiles.py ../../campaign/function_inputs.py ../../campaign/pow_inputs.py
        ../math/power/pow/corpus.json ../math/power/pow/corpus.zip ../math/power/pow/hard/corpus.zip)
    get_target_property(imported ccmath::ccmath IMPORTED)
    if (imported)
        get_target_property(ccmath_include ccmath::ccmath INTERFACE_INCLUDE_DIRECTORIES)
    else ()
        get_target_property(ccmath_root ccmath::ccmath SOURCE_DIR)
        set(ccmath_include "${ccmath_root}/include")
    endif ()
    set(simd_probe CMAKE_FLAGS "-DINCLUDE_DIRECTORIES:STRING=${ccmath_include}" COMPILE_DEFINITIONS -DCCM_BENCH_SUITE)
endif ()

try_run(platform_status platform_compiled "${CMAKE_CURRENT_BINARY_DIR}/probe" "${CMAKE_CURRENT_SOURCE_DIR}/platform.cpp"
        CXX_STANDARD 20 CXX_STANDARD_REQUIRED YES ${simd_probe}
        RUN_OUTPUT_VARIABLE platform_json)
if (NOT platform_compiled OR NOT platform_status EQUAL 0)
    message(FATAL_ERROR "Could not determine the benchmark target's native number formats")
endif ()
execute_process(
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/prepare_corpus.py"
                "${corpus_dir}" "${generated_dir}" "${platform_json}" "${CCM_BENCHMARK_COMPARISONS}"
                "${CCM_BENCHMARK_FUNCTION}" "${families_dir}" "${CCM_PR_CASES}" "${CCM_BENCHMARK_GCEM}"
                "${CCM_BENCH_SUITE}"
        OUTPUT_VARIABLE families OUTPUT_STRIP_TRAILING_WHITESPACE
        COMMAND_ERROR_IS_FATAL ANY)

function(add_suite_binary mode)
    set(directory "${generated_dir}")
    if (CCM_BENCH_SUITE)
        string(APPEND directory "/${mode}")
    endif ()
    set(kernels)
    foreach (family IN LISTS ARGN)
        list(APPEND kernels "${directory}/${family}.cpp")
    endforeach ()

    string(REPLACE "ccmath_" "" name "${mode}")
    set(target ccm_benchmark_${name})
    if (mode STREQUAL "ccmath_public")
        set(target ccm_benchmark_standard)
    endif ()
    add_executable(${target} EXCLUDE_FROM_ALL harness.cpp kernels.cpp ${kernels})
    target_compile_features(${target} PRIVATE cxx_std_20)
    target_link_libraries(${target} PRIVATE ccmath::ccmath benchmark::benchmark)
    if (CCM_BENCHMARK_COMPARISONS AND mode STREQUAL "ccmath_public")
        target_link_libraries(${target} PRIVATE ccmath::bench_libms)
    endif ()
    target_include_directories(${target} PRIVATE "${CCMATH_BENCH_ROOT}" "${CMAKE_CURRENT_SOURCE_DIR}" "${directory}")
    target_compile_definitions(${target} PRIVATE CCM_STANDARD_CORPUS_DIRECTORY="${corpus_dir}")
    set_target_properties(${target} PROPERTIES INTERPROCEDURAL_OPTIMIZATION OFF RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/..")
    if (MSVC)
        target_compile_options(${target} PRIVATE /fp:precise /bigobj)
        target_link_options(${target} PRIVATE "/MAP:${CMAKE_CURRENT_BINARY_DIR}/../${target}.map" /OPT:NOICF)
    else ()
        target_compile_options(${target} PRIVATE -fno-lto -fno-fast-math -ffp-contract=off)
        target_link_options(${target} PRIVATE -fno-lto)
    endif ()

    if (mode STREQUAL "ccmath_deterministic")
        target_compile_definitions(${target} PRIVATE CCM_CONFIG_DETERMINISTIC)
    elseif (mode STREQUAL "ccmath_generic")
        target_compile_definitions(${target} PRIVATE CCM_CONFIG_DISABLE_COMPARISON_BUILTINS)
    elseif (mode STREQUAL "ccmath_no_simd")
        target_compile_definitions(${target} PRIVATE CCM_CONFIG_DISABLE_RUNTIME_SIMD)
    endif ()

    if (CCM_BENCH_SUITE)
        target_compile_definitions(${target} PRIVATE CCM_BENCH_SUITE)
        add_dependencies(ccm_benchmark_suite ${target})
    elseif (CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        set_source_files_properties(${kernels} PROPERTIES COMPILE_OPTIONS "-fno-tree-vectorize;-fno-tree-slp-vectorize")
    else ()
        set_source_files_properties(${kernels} PROPERTIES COMPILE_OPTIONS "-fno-vectorize;-fno-slp-vectorize")
    endif ()
endfunction()

if (CCM_BENCH_SUITE)
    add_custom_target(ccm_benchmark_suite)
    include("${generated_dir}/suite.cmake")
else ()
    add_suite_binary(ccmath_public ${families})
endif ()

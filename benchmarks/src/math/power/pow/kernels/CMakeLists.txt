include(CheckLibraryExists)

set(CMAKE_CXX_EXTENSIONS OFF)

add_library(ccm_pow_bench_kernels STATIC)
target_include_directories(ccm_pow_bench_kernels PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(ccm_pow_bench_kernels PRIVATE cxx_std_23)
set_property(TARGET ccm_pow_bench_kernels PROPERTY INTERPROCEDURAL_OPTIMIZATION OFF)

if (CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
  set(scalar_flags -fno-tree-vectorize -fno-tree-slp-vectorize)
else ()
  set(scalar_flags -fno-vectorize -fno-slp-vectorize)
endif ()

if (CCM_BENCHMARK_COMPARISONS AND CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64)$")
  find_library(pow_mvec mvec)
endif ()

function(pow_kernel name category implementation)
  cmake_parse_arguments(K "RUNTIME;FIXED" "DEPENDENCY;ISA;BYTES;FLOAT_SYMBOL;DOUBLE_SYMBOL" "" ${ARGN})
  set(reason nullptr)
  if (K_DEPENDENCY AND NOT ${K_DEPENDENCY}_include)
    set(reason "\"supply CCM_BENCH_${K_DEPENDENCY}_INCLUDE or enable CCM_BENCH_POW_FETCH_REFERENCES\"")
  endif ()

  if (K_ISA)
    if (pow_mvec)
      check_library_exists("${pow_mvec}" "${K_FLOAT_SYMBOL}" "" have_${name}_float)
      check_library_exists("${pow_mvec}" "${K_DOUBLE_SYMBOL}" "" have_${name}_double)
    endif ()

    if (NOT pow_mvec OR NOT have_${name}_float OR NOT have_${name}_double)
      set(reason "\"requires x86-64 Linux with both libmvec ${K_ISA} pow entries\"")
    endif ()
  endif ()

  if (reason STREQUAL "nullptr")
    set(target "pow_kernel_${name}")
    if (K_ISA)
      add_library(${target} OBJECT vector.cpp)
      target_compile_definitions(${target} PRIVATE CCM_POW_BYTES=${K_BYTES}
        CCM_POW_FLOAT_SYMBOL=${K_FLOAT_SYMBOL} CCM_POW_DOUBLE_SYMBOL=${K_DOUBLE_SYMBOL})
      target_compile_options(${target} PRIVATE "-m${K_ISA}")
      target_link_libraries(ccm_pow_bench_kernels PUBLIC "${pow_mvec}")
      set(reason "(__builtin_cpu_supports(\"${K_ISA}\") ? nullptr : \"CPU lacks ${K_ISA}\")")
    else ()
      add_library(${target} OBJECT scalar.cpp)
    endif ()

    target_compile_features(${target} PRIVATE cxx_std_23)
    target_compile_definitions(${target} PRIVATE CCM_POW_NAMESPACE=${name}_batch
      CCM_POW_${implementation} $<$<BOOL:${K_RUNTIME}>:CCM_POW_RUNTIME> $<$<BOOL:${K_FIXED}>:CCM_POW_FIXED>)
    set_property(TARGET ${target} PROPERTY INTERPROCEDURAL_OPTIMIZATION OFF)
    target_compile_options(${target} PRIVATE -O3 -fno-lto -fno-fast-math -fno-omit-frame-pointer ${scalar_flags} -ffp-contract=off)

    if (K_DEPENDENCY)
      target_include_directories(${target} SYSTEM PRIVATE "${${K_DEPENDENCY}_include}")
    elseif (implementation STREQUAL "GENERIC" OR implementation STREQUAL "PUBLIC")
      target_link_libraries(${target} PRIVATE ccmath::ccmath)
    endif ()

    target_sources(ccm_pow_bench_kernels PRIVATE $<TARGET_OBJECTS:${target}>)
    string(APPEND declarations "namespace ${name}_batch { extern const KernelFunctions table; }\n")
    set(table "&${name}_batch::table")
  else ()
    set(table nullptr)
  endif ()

  string(APPEND entries "\tappend(\"${name}\", \"${category}\", ${table}, ${reason});\n")
  set(declarations "${declarations}" PARENT_SCOPE)
  set(entries "${entries}" PARENT_SCOPE)
endfunction()

pow_kernel(ccmath_generic "strict generic" GENERIC RUNTIME FIXED)
pow_kernel(ccmath_public "strict public API" PUBLIC RUNTIME FIXED)
if (CCM_BENCHMARK_COMPARISONS)
  pow_kernel(add_control "addition control" ADD RUNTIME)
  pow_kernel(multiply "fixed multiplication chain" MULTIPLY FIXED)
  pow_kernel(boost_math "integer exponent template" BOOST FIXED DEPENDENCY BOOST)

  if (CCM_BENCHMARK_GCEM)
    pow_kernel(gcem "strict generic" GCEM RUNTIME FIXED DEPENDENCY GCEM)
    pow_kernel(gcem_integer "integer exponent overload" GCEM_INTEGER FIXED DEPENDENCY GCEM)
  endif ()

  pow_kernel(libmvec_sse2 "explicit SIMD 128-bit" VECTOR RUNTIME ISA sse2 BYTES 16 FLOAT_SYMBOL _ZGVbN4vv_powf DOUBLE_SYMBOL _ZGVbN2vv_pow)
  pow_kernel(libmvec_avx2 "explicit SIMD 256-bit" VECTOR RUNTIME FIXED ISA avx2 BYTES 32 FLOAT_SYMBOL _ZGVdN8vv_powf DOUBLE_SYMBOL _ZGVdN4vv_pow)
  pow_kernel(libmvec_avx512 "explicit SIMD 512-bit" VECTOR RUNTIME FIXED ISA avx512f BYTES 64 FLOAT_SYMBOL _ZGVeN16vv_powf DOUBLE_SYMBOL _ZGVeN8vv_pow)
endif ()

configure_file(registry.cpp.in registry.cpp @ONLY)
target_sources(ccm_pow_bench_kernels PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/registry.cpp")

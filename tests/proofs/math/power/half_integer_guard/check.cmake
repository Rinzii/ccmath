# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
cmake_minimum_required(VERSION 3.18)
include("${CMAKE_CURRENT_LIST_DIR}/../native_replay/common.cmake")
set(here "${CMAKE_CURRENT_LIST_DIR}")
set(header "${headers}/ccmath/math/power/__pow/pow_impl.hpp")

function(check_guard text origin)
    # The second definition with this signature is the forwarding wrapper.
    string(REPLACE " " "" signature "constexpr double pow_impl(double base, double exp) noexcept {")
    string(FIND "${text}" "${signature}" start)
    if(start EQUAL -1)
        message(FATAL_ERROR "${origin}: missing binary64 pow_impl")
    endif()

    string(LENGTH "${signature}" skip)
    math(EXPR start "${start} + ${skip}")
    string(SUBSTRING "${text}" ${start} -1 body)
    string(FIND "${body}" "${signature}" end)
    if(end EQUAL -1)
        message(FATAL_ERROR "${origin}: cannot isolate binary64 pow_impl from its wrapper")
    endif()

    string(SUBSTRING "${body}" 0 ${end} body)
    string(REPLACE " " "" mask "const auto exp_abs = exp_bits.uintval() & ~FPBits_t::sign_mask;")
    string(FIND "${body}" "${mask}" magnitude)
    string(REPLACE " " "" guard "if (fraction_bits == 1 && exp_abs <= support::bit_cast<std::uint64_t>(1024.0)) { const double two_exp = exp * 2.0;")
    string(FIND "${body}" "${guard}" position)
    string(REGEX MATCHALL "exp\\*2[.]0" doublings "${body}")
    list(LENGTH doublings count)
    if(magnitude EQUAL -1 OR position LESS magnitude OR NOT count EQUAL 1)
        message(FATAL_ERROR "${origin}: expected the magnitude test before the only doubling of exp")
    endif()
endfunction()

compact_header(text "${header}")
check_guard("${text}" "pow_impl.hpp")

replay_run(${cxx} --version)
string(REGEX MATCH "^[^\n]+" compiler "${output}")

# Some compilers fold overflowing products. Check the guard order after macro expansion.
replay_run(${cxx} -E -P "${here}/repro.cpp")
string(REGEX REPLACE "[ \t\r\n]+" "" text "${output}")
check_guard("${text}" "preprocessed repro.cpp")
replay_run(${cxx} -fsyntax-only "${here}/repro.cpp")
message(STATUS "${compiler}: integer, half-integer and signed overflow-boundary constexpr witnesses passed")

replay_run(sollya --noprompt --warnonstderr "${here}/witness.sollya")
if(NOT output MATCHES "(^|\n)PASS binary64 witnesses$" OR output MATCHES "FAIL")
    message(FATAL_ERROR "Sollya did not confirm the overflow witnesses:\n${output}")
endif()

message(STATUS "${output}")

find_program(PYTHON3 python3 REQUIRED)
set(check_gappa "${proofs}/../../tools/proofs/check_gappa.py")
replay_run("${PYTHON3}" "${check_gappa}" "${here}/doubling.g")
file(READ "${here}/doubling.g" proof)

function(reject_bound goal false_goal reason)
    string(REPLACE "${goal}" "${false_goal}" bad "${proof}")
    if(bad STREQUAL proof)
        message(FATAL_ERROR "Missing Gappa goal: ${goal}")
    endif()

    file(WRITE "${work}/control.g" "${bad}")
    execute_process(COMMAND "${PYTHON3}" "${check_gappa}" "${work}/control.g" WORKING_DIRECTORY "${work}"
        RESULT_VARIABLE rc ERROR_VARIABLE diagnostic)
    if(NOT rc MATCHES "^[1-9][0-9]*$" OR NOT diagnostic MATCHES "${reason}")
        message(FATAL_ERROR "Gappa did not reject ${false_goal} as expected (${rc}):\n${diagnostic}")
    endif()
endfunction()

reject_bound("d in [-2048,2048]" "d in [-2048,2047]" "BND\\(d\\)")
foreach(mode ne up dn zr)
    set(term "float<ieee_64,${mode}>(d) - d in")
    reject_bound("${term} [0,0]" "${term} [1,1]" "Error: (no contradiction was found|some properties were not satisfied)")
endforeach()

message(STATUS "Gappa: false endpoint and false roundoff rejected for ne, up, dn and zr")

file(REMOVE_RECURSE "${work}")

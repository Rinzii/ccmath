# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
cmake_minimum_required(VERSION 3.18)
include("${CMAKE_CURRENT_LIST_DIR}/../native_replay/common.cmake")

# Exercise the real binder against a shadow include tree, never changing the checkout.
if(DEFINED MUTANT_HEADERS)
    file(REMOVE_RECURSE "${work}")
    set(headers "${MUTANT_HEADERS}")
    include("${CMAKE_CURRENT_LIST_DIR}/source_binding.cmake")
    return()
endif()

set(pow_header ccmath/math/power/__pow/pow_impl.hpp)
set(original "${headers}")
file(READ "${original}/${pow_header}" production)
set(shadow "${work}/include")
get_filename_component(dir "${shadow}/${pow_header}" DIRECTORY)
file(MAKE_DIRECTORY "${dir}")
foreach(header ccmath/math/power/pow.hpp ccmath/math/power/__pow/kernel.hpp ccmath/math/power/__pow/policy.hpp ccmath/__internal/support/fp/fp_bits.hpp
               ccmath/__internal/support/bits.hpp ccmath/__internal/types/sign.hpp)
    configure_file("${original}/${header}" "${shadow}/${header}" COPYONLY)
endforeach()

function(reject_header old new source marker)
    string(REPLACE "${old}" "${new}" mutant "${production}")
    if(mutant STREQUAL production)
        message(FATAL_ERROR "Negative control did not change ${old}")
    endif()

    file(WRITE "${shadow}/${pow_header}" "${mutant}")
    execute_process(COMMAND "${CMAKE_COMMAND}" "-DMUTANT_HEADERS=${shadow}" -P "${CMAKE_CURRENT_LIST_FILE}"
        RESULT_VARIABLE status ERROR_VARIABLE diagnostic)
    string(REGEX REPLACE "[ \t\r\n]+" " " diagnostic "${diagnostic}")
    string(FIND "${diagnostic}" "${source}: changed source at ${marker}" found)
    if(NOT status STREQUAL "1" OR found EQUAL -1)
        message(FATAL_ERROR "Expected the ${marker} binding to reject the mutation (${status}): ${diagnostic}")
    endif()
endfunction()

reject_header("x_e + lsb >= unit_exponent" "x_e + lsb > unit_exponent" impl "constexprboolis_integer(")
reject_header("sign = FPBits_t::sign_mask;" "sign = 0;" impl "constexprdoublepow_impl(")

configure_file("${original}/${pow_header}" "${shadow}/${pow_header}" COPYONLY)
set(pow_header ccmath/math/power/pow.hpp)
file(READ "${original}/${pow_header}" production)
reject_header("_internal::rt::pow_rt(base, exp)" "_internal::rt::pow_rt(exp, base)" public "#endif{if(")
reject_header("const T reference = _internal::gen::pow_gen(base, exp)" "const T reference = _internal::gen::pow_gen(exp, base)" public "#endif{if(")

replay_run(sollya --noprompt --warnonstderr "${CMAKE_CURRENT_LIST_DIR}/huge_exponent.sollya" --args 0x1p62)
if(output MATCHES "PASS")
    message(FATAL_ERROR "Certified an exponent cutoff below the underflow threshold")
endif()

# Also check that a wrong decoder fails its semantic theorem even if the source hash is untouched.
file(READ "${proofs}/lean/CCMath/Math/Power/Pow/SpecialCases.lean" model)
string(REPLACE "bitSum w == 1023 + 52" "bitSum w == 1023 + 53" wrong "${model}")
if(wrong STREQUAL model)
    message(FATAL_ERROR "Missing odd-integer decoder in Lean model")
endif()

# Check the error's location, not wording from a particular version of the tactic.
string(REGEX MATCH "^(.*\n)theorem odd_integer_decoder " upto "${wrong}")
string(LENGTH "${CMAKE_MATCH_1}" before_size)
if(NOT upto OR NOT before_size GREATER 0)
    message(FATAL_ERROR "Cannot locate odd_integer_decoder")
endif()
string(REGEX REPLACE "[^\n]" "" before_lines "${CMAKE_MATCH_1}")
string(LENGTH "${before_lines}" before)
string(SUBSTRING "${wrong}" ${before_size} -1 tail)
string(FIND "${tail}" "\n\n" finish)
string(SUBSTRING "${tail}" 0 ${finish} theorem)
string(REGEX REPLACE "[^\n]" "" theorem_lines "${theorem}")
string(LENGTH "${theorem_lines}" size)
math(EXPR last "${before} + ${size} + 1")
file(WRITE "${work}/Mutant.lean" "${wrong}")
execute_process(COMMAND lean -DwarningAsError=true -DautoImplicit=false Mutant.lean WORKING_DIRECTORY "${work}"
    RESULT_VARIABLE status OUTPUT_VARIABLE diagnostic ERROR_VARIABLE err)
string(REGEX MATCH "Mutant[.]lean:([0-9]+):[0-9]+: error:" first_error "${diagnostic}")
if(NOT status STREQUAL "1" OR NOT first_error OR NOT CMAKE_MATCH_1 GREATER before OR CMAKE_MATCH_1 GREATER last)
    message(FATAL_ERROR "Expected the parity theorem to reject the shifted unit exponent (${status}): ${diagnostic}${err}")
endif()

message(STATUS "Negative controls: rejected incorrect integer and parity tests, sign mask, public arguments and saturation cutoff")
file(REMOVE_RECURSE "${work}")

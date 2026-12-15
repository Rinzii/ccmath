# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
cmake_minimum_required(VERSION 3.18)
include("${CMAKE_CURRENT_LIST_DIR}/../native_replay/common.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/source_binding.cmake")

string(REPLACE " " "" compact "${impl}")
string(REGEX MATCH "if\\(exp_bits[.]abs\\(\\)[.]get_val\\(\\)>=((0x[0-9a-f]+[.][0-9a-f]+p[+-]?[0-9]+))\\)" guard "${compact}")
if(NOT guard)
    message(FATAL_ERROR "Missing binary64 exponent cutoff")
endif()
set(cutoff "${CMAKE_MATCH_1}")
replay_run(sollya --noprompt --warnonstderr "${CMAKE_CURRENT_LIST_DIR}/huge_exponent.sollya" --args ${cutoff})
if(NOT output STREQUAL "PASS huge exponent range")
    message(FATAL_ERROR "Huge exponent cutoff is not sufficient: ${cutoff}")
endif()
message(STATUS "${output}")

replay_run(${cxx} -frounding-math "${CMAKE_CURRENT_LIST_DIR}/replay.cpp" -o special_cases)
replay_run("${work}/special_cases")
message(STATUS "C++: pow_gen<double> special-case witnesses passed in all four modes")

replay_run("${CMAKE_COMMAND}" -P "${CMAKE_CURRENT_LIST_DIR}/negative_control.cmake")
string(REGEX REPLACE "^-- " "" output "${output}")
message(STATUS "${output}")

file(REMOVE_RECURSE "${work}")

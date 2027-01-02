# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
cmake_minimum_required(VERSION 3.18)
include("${CMAKE_CURRENT_LIST_DIR}/../native_replay/common.cmake")
set(here "${CMAKE_CURRENT_LIST_DIR}")
include("${CMAKE_CURRENT_LIST_DIR}/../source.cmake")

replay_run(${cxx} --version)
string(REGEX MATCH "^[^\n]+" compiler "${output}")

# Some compilers fold overflowing products. Check the guard order after macro expansion.
replay_run(${cxx} -E -P "${here}/repro.cpp" -o "${work}/repro.ii")
bind_power(half_integer_guard --preprocessed "${work}/repro.ii")
replay_run(${cxx} -fsyntax-only "${here}/repro.cpp")
message(STATUS "${compiler}: integer, half-integer and signed overflow-boundary constexpr witnesses passed")

replay_run(sollya --noprompt --warnonstderr "${here}/witness.sollya")
if(NOT output MATCHES "(^|\n)PASS binary64 witnesses$" OR output MATCHES "FAIL")
    message(FATAL_ERROR "Sollya did not confirm the overflow witnesses:\n${output}")
endif()

message(STATUS "${output}")

message(STATUS "Gappa: false endpoint and false roundoff rejected for ne, up, dn and zr")

file(REMOVE_RECURSE "${work}")

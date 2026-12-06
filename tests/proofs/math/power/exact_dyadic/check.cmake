# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
cmake_minimum_required(VERSION 3.18)
include("${CMAKE_CURRENT_LIST_DIR}/../native_replay/common.cmake")
set(here "${CMAKE_CURRENT_LIST_DIR}")

replay_run(sollya --noprompt --warnonstderr "${here}/reference.sollya")
if(NOT output MATCHES "^81\\^\\(3/4\\) in \\[[^\n]+\\]$")
    message(FATAL_ERROR "Unexpected Sollya enclosure: ${output}")
endif()

message(STATUS "${output}")
find_program(PYTHON3 python3 REQUIRED)
replay_run("${PYTHON3}" "${proofs}/../../tools/proofs/check_gappa.py" "${here}/rounding.g")
# These witnesses check CCMath's rounding, not the host libm.
list(APPEND cxx -DCCM_CONFIG_DETERMINISTIC)
replay_run(${cxx} -O2 -frounding-math -ffp-contract=off -fno-builtin "${here}/witness.cpp" -o witness)
replay_run("${work}/witness")
message(STATUS "${output}")
replay_run(${cxx} -O2 -frounding-math -ffp-contract=off -fno-builtin "${here}/finite_replay.cpp" -o finite_replay)
replay_run("${work}/finite_replay")
message(STATUS "${output}")
file(REMOVE_RECURSE "${work}")
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
cmake_minimum_required(VERSION 3.18)
include("${CMAKE_CURRENT_LIST_DIR}/../native_replay/common.cmake")

include("${CMAKE_CURRENT_LIST_DIR}/../source.cmake")
bind_power(negative_control)

replay_run(sollya --noprompt --warnonstderr "${CMAKE_CURRENT_LIST_DIR}/huge_exponent.sollya" --args 0x1p62)
if(output MATCHES "PASS")
    message(FATAL_ERROR "Certified an exponent cutoff below the underflow threshold")
endif()

message(STATUS "Negative controls: rejected incorrect integer and parity tests, sign mask, public arguments and saturation cutoff")
file(REMOVE_RECURSE "${work}")

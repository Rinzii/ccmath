# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
cmake_minimum_required(VERSION 3.18)
get_filename_component(root "${CMAKE_CURRENT_LIST_DIR}/../../../../.." ABSOLUTE)
include("${CMAKE_CURRENT_LIST_DIR}/../source.cmake")
bind_power(ld80)
if(SMOKE)
    return()
endif()

find_program(SOLLYA sollya REQUIRED)
set(script "${root}/tools/proofs/math/power/validate_powl_ld80_kernel.sollya")
execute_process(COMMAND "${SOLLYA}" --noprompt --warnonstderr "${script}" --args "${POW_LOG2_COEFFS}" "${POW_EXP2_COEFFS}"
                RESULT_VARIABLE status OUTPUT_VARIABLE out ERROR_VARIABLE err OUTPUT_STRIP_TRAILING_WHITESPACE)
if(NOT status STREQUAL "0" OR NOT err STREQUAL "" OR NOT out MATCHES "(^|\n)PASS ld80 polynomials$")
    message(FATAL_ERROR "ld80 polynomial check failed (${status}):\n${out}\n${err}")
endif()

message(STATUS "${out}")

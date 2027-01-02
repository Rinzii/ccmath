# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
cmake_minimum_required(VERSION 3.18)
set(here "${CMAKE_CURRENT_LIST_DIR}")
get_filename_component(power "${here}/.." ABSOLUTE)
include("${power}/source.cmake")

if(SMOKE)
    bind_power(polynomial)
else()
    bind_power(polynomial --gappa)
    foreach(kind IN ITEMS float_log double_log float_exp double_exp)
        message(STATUS "${kind}: Gappa evaluation error bounded by ${${kind}_bound}")
    endforeach()
endif()

message(STATUS "pow double and float polynomial source bindings: PASS")
if(SMOKE)
    return()
endif()

find_program(SOLLYA sollya REQUIRED)
function(check_sollya file verdict)
    execute_process(COMMAND "${SOLLYA}" --noprompt --warnonstderr "${file}" --args ${ARGN}
                    RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(NOT rc STREQUAL "0" OR NOT err STREQUAL "" OR NOT out MATCHES "(^|\n)PASS ${verdict}$")
        message(FATAL_ERROR "${file}: ${rc}\n${out}\n${err}")
    endif()
    message(STATUS "${out}")
endfunction()

check_sollya("${here}/reduction.sollya" "reduction" "${R}" "${RD}" "${CD}" "${LOG2_R}" "${R2}")
set(bounds "${power}/pow_polynomial_bounds.sollya")
check_sollya("${bounds}" "double exp" double "${double_exp_bound}" "${POW_EXP2_COEFFS}"
             "${POW_LOG2_COEFFS}" "${POW_DD_LOG2P_COEFFS}" "${POW_DD_EXP2_COEFFS}")
check_sollya("${bounds}" "float exp" float "${float_exp_bound}" "${POW_EXP2_COEFFS}")

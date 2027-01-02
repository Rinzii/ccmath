# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
cmake_minimum_required(VERSION 3.18)

set(here "${CMAKE_CURRENT_LIST_DIR}")
get_filename_component(root "${here}/../../../../.." ABSOLUTE)
include("${CMAKE_CURRENT_LIST_DIR}/../source.cmake")
bind_power(fast)
if(SMOKE)
    return()
endif()

include("${here}/../native_replay/common.cmake")
find_program(SOLLYA sollya REQUIRED)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
include("${here}/../exp_residual/domain.cmake")
replay_run("${SOLLYA}" --noprompt --warnonstderr "${here}/../pow_double_fast.sollya" --args
    ${zmax} ${POW_FAST_Y6_LIMIT} ${POW_LOG2_COEFFS} ${POW_FAST_EXP2_C1} ${POW_FAST_EXP2_COEFFS} ${RD} ${CD} ${LOG2_R_TD} ${EXP2_MID1})
string(REPLACE "\n" ";" approx "${output}")
list(LENGTH approx count)
if(NOT count EQUAL 6)
    message(FATAL_ERROR "Expected six Sollya endpoints: ${output}")
endif()

set(literal "[+-]?(0x[0-9a-fA-F]+(\\.[0-9a-fA-F]*)?[pP][+-]?[0-9]+|(0|[1-9][0-9]*)(\\.0+)?)")
foreach(value IN LISTS approx)
    if(NOT value MATCHES "^${literal}$")
        message(FATAL_ERROR "Invalid Sollya endpoint: ${value}")
    endif()
endforeach()

list(POP_BACK approx mid_max)
list(REMOVE_AT POW_LOG2_COEFFS 0)
if(QUICK)
    set(mode quick)
    set(expected "8 48")
else()
    set(mode full)
    set(expected "256 12288")
endif()

replay_run("${CMAKE_COMMAND}" -E env "PYTHONPATH=${root}/tools/proofs" "${Python3_EXECUTABLE}" -B "${here}/sweep.py"
    ${mode} ${zmax} ${mid_max} ${POW_LOG2_COEFFS} ${POW_FAST_EXP2_C1} ${POW_FAST_EXP2_COEFFS})
string(REPLACE "\n" ";" bounds "${output}")
list(POP_FRONT bounds counts)
list(LENGTH bounds count)
if(NOT counts STREQUAL expected OR NOT count EQUAL 10)
    message(FATAL_ERROR "Incomplete Gappa sweep: ${output}")
endif()

foreach(value IN LISTS bounds)
    if(NOT value MATCHES "^[0-9]+b-[0-9]+$")
        message(FATAL_ERROR "Invalid Gappa bound: ${value}")
    endif()
endforeach()

replay_run("${SOLLYA}" --noprompt --warnonstderr "${here}/budget.sollya" --args ${zmax} ${POW_FAST_ERR_BASE} ${POW_FAST_ERR_PER_Y6}
    ${approx} ${POW_FAST_EXP2_COEFFS} ${bounds})
if(NOT output MATCHES "(^|\n)Source error constants dominate$")
    message(FATAL_ERROR "Fast rounding budget failed: ${output}")
endif()

message(STATUS "Gappa log/exp cases: ${counts}. ${output}")

file(REMOVE_RECURSE "${work}")

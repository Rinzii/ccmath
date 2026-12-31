# Copyright (c) CCMath contributors
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
cmake_minimum_required(VERSION 3.18)

include("${CMAKE_CURRENT_LIST_DIR}/../source.cmake")
bind_power(exact_fma)
if(SMOKE)
    return()
endif()

find_program(sollya sollya REQUIRED)
execute_process(COMMAND "${sollya}" --noprompt --warnonstderr "${CMAKE_CURRENT_LIST_DIR}/range.sollya" --args ${bounds}
    RESULT_VARIABLE rc OUTPUT_VARIABLE verdict ERROR_VARIABLE diagnostics OUTPUT_STRIP_TRAILING_WHITESPACE)
if(NOT rc STREQUAL "0" OR NOT diagnostics STREQUAL "" OR NOT verdict STREQUAL "exact_fma binary64 exponent bounds verified")
    message(FATAL_ERROR "Sollya: ${verdict}\n${diagnostics}")
endif()
message(STATUS "${verdict}")

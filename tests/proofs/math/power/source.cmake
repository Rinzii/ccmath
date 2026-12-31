# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
include_guard()
find_program(PYTHON3 python3 REQUIRED)
get_filename_component(proof_tools "${CMAKE_CURRENT_LIST_DIR}/../../../../tools/proofs" ABSOLUTE)

function(bind_power stage)
    execute_process(COMMAND "${PYTHON3}" "${proof_tools}/math/power/power_bindings.py" "${stage}" ${ARGN}
        RESULT_VARIABLE status OUTPUT_VARIABLE fields ERROR_VARIABLE diagnostics OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(NOT status STREQUAL "0" OR NOT diagnostics STREQUAL "")
        message(FATAL_ERROR "${stage} source binding failed (${status}):\n${diagnostics}")
    endif()

    string(REPLACE "\n" ";" fields "${fields}")
    foreach(field IN LISTS fields)
        string(FIND "${field}" "=" split)
        if(split LESS 1)
            message(FATAL_ERROR "Invalid ${stage} binding: ${field}")
        endif()

        string(SUBSTRING "${field}" 0 ${split} name)
        math(EXPR first "${split} + 1")
        string(SUBSTRING "${field}" ${first} -1 values)
        if(NOT name STREQUAL "power_dir")
            string(REPLACE " " ";" values "${values}")
        endif()

        set(${name} "${values}" PARENT_SCOPE)
    endforeach()
endfunction()

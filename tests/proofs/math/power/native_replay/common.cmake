# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
include_guard()

get_filename_component(proofs "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
get_filename_component(headers "${proofs}/../../include" ABSOLUTE)

set(tmp "$ENV{TMPDIR}")
if(NOT tmp)
    set(tmp "$ENV{TEMP}")
endif()
if(NOT tmp)
    set(tmp /tmp)
endif()
string(RANDOM LENGTH 20 nonce)
set(work "${tmp}/ccmath-pow-${nonce}")
file(MAKE_DIRECTORY "${work}")

set(cxx c++)
if(NOT "$ENV{CXX}" STREQUAL "")
    if(EXISTS "$ENV{CXX}")
        set(cxx "$ENV{CXX}")
    else()
        separate_arguments(cxx NATIVE_COMMAND "$ENV{CXX}")
    endif()
endif()
list(APPEND cxx -std=c++17 "-I${headers}")

# Sollya and leanexport can report errors on stderr with a zero exit status.
function(replay_run)
    execute_process(COMMAND ${ARGV} WORKING_DIRECTORY "${work}"
        RESULTS_VARIABLE statuses OUTPUT_VARIABLE output ERROR_VARIABLE diagnostic
        OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_STRIP_TRAILING_WHITESPACE)
    foreach(status IN LISTS statuses)
        if(NOT status STREQUAL "0" OR NOT diagnostic STREQUAL "")
            message(FATAL_ERROR "${ARGV0} (${statuses}):\n${output}\n${diagnostic}")
        endif()
    endforeach()
    set(output "${output}" PARENT_SCOPE)
endfunction()

function(compact_header out header)
    file(READ "${header}" text)
    string(REGEX REPLACE "/\\*([^*]|\\*+[^*/])*\\*+/" "" text "${text}")
    string(REGEX REPLACE "//[^\n]*|[ \t\r\n]+" "" text "${text}")
    set(${out} "${text}" PARENT_SCOPE)
endfunction()
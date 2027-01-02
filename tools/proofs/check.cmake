# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
# cmake -P tools/proofs/check.cmake <file or source directory>
cmake_minimum_required(VERSION 3.18)

if(NOT CMAKE_ARGC EQUAL 4)
    message(FATAL_ERROR "Expected one proof file or source directory")
endif()

get_filename_component(source "${CMAKE_ARGV3}" ABSOLUTE)
if(IS_DIRECTORY "${source}")
    file(GLOB_RECURSE lean LIST_DIRECTORIES false "${source}/*.lean")
    file(GLOB_RECURSE gappa LIST_DIRECTORIES false "${source}/*.g")
elseif(EXISTS "${source}")
    if(source MATCHES "[.]lean$")
        set(lean TRUE)
    elseif(source MATCHES "[.]g$")
        set(gappa TRUE)
    endif()
endif()

if(NOT lean AND NOT gappa)
    message(FATAL_ERROR "No .lean or .g proof source at ${source}")
endif()

if(gappa)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    execute_process(COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_LIST_DIR}/check_gappa.py" "${source}"
                    RESULT_VARIABLE status)
    if(NOT status STREQUAL "0")
        message(FATAL_ERROR "Gappa replay failed at ${source}: ${status}")
    endif()
endif()

if(lean)
    include("${CMAKE_CURRENT_LIST_DIR}/check_lean.cmake")
endif()

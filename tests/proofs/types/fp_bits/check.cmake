# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
cmake_minimum_required(VERSION 3.18)
get_filename_component(root "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
include("${CMAKE_CURRENT_LIST_DIR}/../headers.cmake")

type_replay_directory(work)
file(MAKE_DIRECTORY "${work}/CCMath/FP")
type_headers(headers "${work}")

function(fail why)
  file(REMOVE_RECURSE "${work}")
  message(FATAL_ERROR "${why}")
endfunction()

function(run)
  execute_process(COMMAND ${ARGV} WORKING_DIRECTORY "${work}" RESULT_VARIABLE status
    OUTPUT_VARIABLE out ERROR_VARIABLE err)
  if(NOT status STREQUAL "0")
    fail("${ARGV0} (${status}): ${out}${err}")
  endif()
  set(output "${out}" PARENT_SCOPE)
endfunction()

find_program(lean lean REQUIRED)
set(ENV{LEAN_PATH} "${work}")
foreach(module IN ITEMS Layout Value Rep FPBits)
  set(file "CCMath/FP/${module}")
  configure_file("${root}/tests/proofs/lean/${file}.lean" "${work}/${file}.lean" COPYONLY)
  run("${lean}" -DwarningAsError=true -DautoImplicit=false -o "${file}.olean" "${file}.lean")
endforeach()
execute_process(COMMAND "${lean}" -DwarningAsError=true -DautoImplicit=false --run "${CMAKE_CURRENT_LIST_DIR}/Replay.lean"
  WORKING_DIRECTORY "${work}" RESULT_VARIABLE status OUTPUT_FILE "${work}/rows" ERROR_VARIABLE err)
if(NOT status STREQUAL "0" OR NOT err STREQUAL "")
  fail("Lean FPBits row export failed: ${err}")
endif()

run("${CMAKE_COMMAND}" -S "${CMAKE_CURRENT_LIST_DIR}" -B build -DCMAKE_BUILD_TYPE=Release "-Dheaders=${headers}")
run("${CMAKE_COMMAND}" --build build --config Release)
file(READ "${work}/build/actual-Release.txt" actual)
run("${actual}" rows)
string(STRIP "${output}" output)
message(STATUS "${output}")

# Change only the normal flag for an x87 unnormal. Keep every other expected bit from Lean.
file(STRINGS "${work}/rows" row REGEX "^80 flags 1 0 0 0 0 [0-9]+$" LIMIT_COUNT 1)
if(NOT row MATCHES "^80 flags 1 0 0 0 0 ([0-9]+)$")
  fail("Missing x87 unnormal in the Lean replay")
endif()
math(EXPR bad "${CMAKE_MATCH_1} ^ 128")
file(WRITE "${work}/bad-rows" "80 flags 1 0 0 0 0 ${bad}\nend 1\n")
execute_process(COMMAND "${actual}" bad-rows WORKING_DIRECTORY "${work}" RESULT_VARIABLE status ERROR_VARIABLE err)
if(NOT status STREQUAL "1" OR NOT err MATCHES "^mismatch 80 flags raw ")
  fail("Expected an x87 classification mismatch: ${status} ${err}")
endif()
message(STATUS "FPBits replay rejected the false x87 normal classification")

file(WRITE "${work}/Mutated.lean" "import CCMath.FP.FPBits\nopen CCMath.FP.FPBits\nexample : getExplicitExponent .binary64 0 = 1 := by decide +kernel\n")
execute_process(COMMAND "${lean}" -DwarningAsError=true -DautoImplicit=false Mutated.lean WORKING_DIRECTORY "${work}"
  RESULT_VARIABLE status OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(NOT status STREQUAL "1" OR NOT "${out}${err}" MATCHES "getExplicitExponent Format.binary64 0 = 1" OR NOT "${out}${err}" MATCHES "is false")
  fail("Explicit exponent control did not fail at the expected proof: ${status} ${out}${err}")
endif()
message(STATUS "FPBits control: the explicit-exponent proof rejected a zero encoding returning exponent one")
file(REMOVE_RECURSE "${work}")

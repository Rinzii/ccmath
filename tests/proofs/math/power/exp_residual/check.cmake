# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
cmake_minimum_required(VERSION 3.18)
set(here "${CMAKE_CURRENT_LIST_DIR}")
get_filename_component(root "${here}/../../../../.." ABSOLUTE)
include("${here}/../native_replay/common.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/../source.cmake")
include("${here}/domain.cmake")

# first_reduction certifies the rounded dx entering fast_log for all mantissa buckets.
replay_run("${CMAKE_COMMAND}" -P "${here}/../first_reduction/check.cmake")

bind_power(exp_residual --observe "${work}/observed.hpp")
replay_run(${cxx} -frounding-math -ffp-contract=off "-I${work}" "-I${power_dir}" "${here}/witness.cpp" -o "${work}/witness")
replay_run("${work}/witness")
message(STATUS "First reduction samples and fast and accurate residual witnesses passed")

if(QUICK)
    file(REMOVE_RECURSE "${work}")
    return()
endif()

list(JOIN POW_LOG2_COEFFS "," coeffs)
list(JOIN LOG2_R_TD "," log_table)
replay_run(sollya --noprompt --warnonstderr "${here}/domain.sollya" --args
    "${coeffs}" "${log_table}" "${POW_DD_EXP2_COEFFS}" ${POW_FAST_Y6_LIMIT} ${zmax})
if(NOT output MATCHES "(^|\n)PASS residual domains$")
    message(FATAL_ERROR "${output}")
endif()
message(STATUS "${output}")

function(instantiate name tag)
    configure_file("${here}/${name}.g.in" "${work}/${name}-${tag}.g" @ONLY)
endfunction()

foreach(mode ne up dn zr)
    set(dmin -1)
    set(dmax 1)
    if(mode STREQUAL "ne")
        # Constant evaluation uses RN and omits the two runtime corrections.
        set(dmin -0.5)
        set(dmax 0.5)
    endif()

    set(lower 0)
    set(upper 131072)
    set(offset 3b51)
    instantiate(nearest ${mode}-positive)
    set(lower -131072)
    set(upper 0)
    instantiate(nearest ${mode}-negative)
    instantiate(split ${mode})
    instantiate(clamp ${mode})
    foreach(inner "" rnd)
        instantiate(fast_log ${mode}-${inner})
        instantiate(fast_product ${mode}-${inner})
    endforeach()
endforeach()

file(COPY "${here}/dekker.g" "${here}/directed.g" "${here}/scaled_midpoint.g" DESTINATION "${work}")
replay_run("${CMAKE_COMMAND}" -P "${root}/tools/proofs/check.cmake" "${work}")

file(REMOVE_RECURSE "${work}")

cmake_minimum_required(VERSION 3.18)

set(ENV{GIT_TERMINAL_PROMPT} 0)
set(git "${GIT_EXECUTABLE}" -C "${source_dir}" -c http.lowSpeedLimit=1 -c http.lowSpeedTime=20)

foreach (attempt RANGE 1 2)
    if (attempt GREATER 1)
        execute_process(COMMAND "${CMAKE_COMMAND}" -E sleep 5)
    endif ()

    foreach (repository IN ITEMS
            https://gitlab.inria.fr/core-math/core-math.git
            https://github.com/nak5124/core-math.git)
        message(STATUS "Fetching CORE-MATH ${revision} from ${repository} (attempt ${attempt})")
        execute_process(COMMAND ${git} config remote.origin.url "${repository}" RESULT_VARIABLE status)
        if (NOT status EQUAL 0)
            message(FATAL_ERROR "Could not configure the CORE-MATH remote in ${source_dir}")
        endif ()

        execute_process(COMMAND ${git} fetch --depth=1 --filter=blob:none origin "${revision}"
                TIMEOUT 60 RESULT_VARIABLE status)
        if (NOT status STREQUAL "0")
            continue()
        endif ()

        execute_process(COMMAND ${git} checkout --quiet --detach "${revision}"
                TIMEOUT 60 RESULT_VARIABLE status)
        if (status STREQUAL "0")
            return()
        endif ()
    endforeach ()
endforeach ()

message(FATAL_ERROR "Could not fetch CORE-MATH ${revision} from either repository. Set CORE_MATH_SOURCE_DIR to a local checkout.")

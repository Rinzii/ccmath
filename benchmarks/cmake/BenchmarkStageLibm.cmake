include_guard(GLOBAL)

function(ccm_bench_stage_libm target provider filename library)
    if (CMAKE_SYSTEM_PROCESSOR STREQUAL "aarch64" OR CMAKE_SYSTEM_PROCESSOR STREQUAL "arm64")
        set(shared_object "0300b700")
    else ()
        set(shared_object "03003e00")
    endif ()

    string(TOUPPER "${provider}" upper)
    set(directory "${CMAKE_CURRENT_BINARY_DIR}/libms/${provider}/lib")
    foreach(input IN ITEMS "${library}" ${ARGN})
        if (NOT IS_ABSOLUTE "${input}" OR NOT EXISTS "${input}" OR IS_DIRECTORY "${input}")
            message(FATAL_ERROR "Expected an absolute shared library path for ${provider}: ${input}")
        endif ()

        file(READ "${input}" identification LIMIT 7 HEX)
        file(READ "${input}" elf_type OFFSET 16 LIMIT 4 HEX)
        if (NOT identification STREQUAL "7f454c46020101" OR NOT elf_type STREQUAL shared_object)
            message(FATAL_ERROR "Expected a Linux ELF shared library for ${CMAKE_SYSTEM_PROCESSOR}: ${input}")
        endif ()

        if (input STREQUAL library)
            set(staged "${filename}")
        else ()
            get_filename_component(staged "${input}" NAME)
        endif ()

        configure_file("${input}" "${directory}/${staged}" COPYONLY)
    endforeach ()

    target_compile_definitions(${target} INTERFACE "CCM_BENCH_${upper}_PATH=\"${directory}/${filename}\"")
endfunction()

include_guard(GLOBAL)

function(ccmath_archive_options name out)
    set(manifest "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/dependencies.txt")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${manifest}")
    file(STRINGS "${manifest}" entries REGEX "^${name} ")
    list(LENGTH entries count)
    if (NOT count EQUAL 1)
        message(FATAL_ERROR "Expected one archive for ${name} in ${manifest}")
    endif ()

    separate_arguments(urls UNIX_COMMAND "${entries}")
    list(POP_FRONT urls package version sha256)
    string(REPLACE "@version@" "${version}" urls "${urls}")
    set(options URL ${urls} URL_HASH "SHA256=${sha256}" TLS_VERIFY ON TIMEOUT 60)

    if (CMAKE_VERSION VERSION_GREATER_EQUAL 3.19)
        list(APPEND options INACTIVITY_TIMEOUT 15)
    endif ()

    # Use extraction time so older archive timestamps cannot hide changes.
    if (POLICY CMP0135 AND NOT "NO_EXTRACT" IN_LIST ARGN)
        if ("PRESERVE_TIMESTAMPS" IN_LIST ARGN)
            list(APPEND options DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
        else ()
            list(APPEND options DOWNLOAD_EXTRACT_TIMESTAMP FALSE)
        endif ()
    endif ()

    set(${out} "${options}" PARENT_SCOPE)
    set(${out}_VERSION "${version}" PARENT_SCOPE)
    set(${out}_SHA256 "${sha256}" PARENT_SCOPE)
endfunction()

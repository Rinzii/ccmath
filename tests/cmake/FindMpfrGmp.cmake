# Discover MPFR and GMP for rigorous oracle validation.
#
# Linux and macOS typically use system pkg-config modules.
# Windows CI uses vcpkg (see cmake/vcpkg/vcpkg.json) with pkgconf and .pc files.

include_guard(DIRECTORY)

set(CCMATH_MPFR_FOUND FALSE)

# vcpkg pkg-config wiring is Windows-only. This is a function (not a macro) so the early
# returns scope to the helper instead of aborting the whole module on Linux and macOS.
function(_ccmath_configure_vcpkg_pkgconfig)
    if (NOT WIN32)
        return()
    endif ()
    if (NOT CMAKE_TOOLCHAIN_FILE MATCHES "vcpkg")
        return()
    endif ()
    if (NOT DEFINED VCPKG_INSTALLED_DIR OR NOT DEFINED VCPKG_TARGET_TRIPLET)
        return()
    endif ()

    set(_vcpkg_triplet_root "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}")
    find_program(CCMATH_PKGCONFIG_EXECUTABLE
            NAMES pkgconf pkg-config
            PATHS
            "${_vcpkg_triplet_root}/tools/pkgconf"
            "${_vcpkg_triplet_root}/tools/pkg-config"
            PATH_SUFFIXES bin
            NO_DEFAULT_PATH
    )
    if (CCMATH_PKGCONFIG_EXECUTABLE)
        set(PKG_CONFIG_EXECUTABLE "${CCMATH_PKGCONFIG_EXECUTABLE}" CACHE FILEPATH "" FORCE)
    endif ()

    set(ENV{PKG_CONFIG_PATH}
            "${_vcpkg_triplet_root}/lib/pkgconfig;${_vcpkg_triplet_root}/share/pkgconfig")
endfunction()

_ccmath_configure_vcpkg_pkgconfig()

include("${CMAKE_CURRENT_LIST_DIR}/ArchiveOptions.cmake")
# MPFR ships generated Makefiles and manuals newer than their inputs.
ccmath_archive_options(mpfr mpfr_archive_options PRESERVE_TIMESTAMPS)
set(ccmath_mpfr_version "${mpfr_archive_options_VERSION}")
find_package(PkgConfig QUIET)
if (PkgConfig_FOUND)
    pkg_check_modules(MPFR QUIET IMPORTED_TARGET GLOBAL "mpfr>=${ccmath_mpfr_version}")
    pkg_check_modules(GMP QUIET IMPORTED_TARGET GLOBAL gmp)
endif ()

if (TARGET PkgConfig::GMP AND NOT TARGET ccmath::mpfr_oracle)
    unset(mpfr_library)
    if (TARGET PkgConfig::MPFR)
        set(mpfr_library PkgConfig::MPFR)
    elseif (UNIX AND NOT CMAKE_CROSSCOMPILING)
        option(CCMATH_FETCH_MPFR "Build MPFR when the installed version is too old or missing" ON)
        if (CCMATH_FETCH_MPFR)
            include("${CMAKE_CURRENT_LIST_DIR}/BuildMpfr.cmake")
            set(mpfr_library ccmath_mpfr_local)
        endif ()
    endif ()

    if (mpfr_library)
        add_library(ccmath_mpfr_oracle INTERFACE)
        target_link_libraries(ccmath_mpfr_oracle INTERFACE ${mpfr_library} PkgConfig::GMP)
        add_library(ccmath::mpfr_oracle ALIAS ccmath_mpfr_oracle)
    endif ()
endif ()

if (TARGET ccmath::mpfr_oracle)
    set(CCMATH_MPFR_FOUND TRUE)
endif ()

if (CCMATH_ENABLE_MPFR_TESTS AND NOT CCMATH_MPFR_FOUND)
    # Fail loudly: silently dropping the requested oracle suite lets CI pass without validation.
    message(FATAL_ERROR
            "MPFR >= ${ccmath_mpfr_version} and GMP are required for MPFR validation. "
            "Install their development packages and pkg-config or enable CCMATH_FETCH_MPFR on native Unix builds.")
endif ()

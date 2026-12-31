include(ExternalProject)

enable_language(C)

find_program(ccmath_make NAMES gmake make REQUIRED)
string(SUBSTRING "${mpfr_archive_options_SHA256}" 0 12 mpfr_id)
set(mpfr_prefix "${CMAKE_CURRENT_BINARY_DIR}/mpfr-${ccmath_mpfr_version}-${mpfr_id}")
set(mpfr_archive "${mpfr_prefix}/lib/libmpfr.a")
file(MAKE_DIRECTORY "${mpfr_prefix}/include")

ExternalProject_Add(ccmath_build_mpfr
        ${mpfr_archive_options}
        PREFIX "${mpfr_prefix}"
        CONFIGURE_COMMAND <SOURCE_DIR>/configure "CC=${CMAKE_C_COMPILER}" --prefix=<INSTALL_DIR> --disable-shared --enable-thread-safe
                          --with-gmp-include=${GMP_INCLUDEDIR} --with-gmp-lib=${GMP_LIBDIR}
        BUILD_COMMAND "${ccmath_make}" -j4
        INSTALL_COMMAND "${ccmath_make}" install
        BUILD_BYPRODUCTS "${mpfr_archive}")

add_library(ccmath_mpfr_local STATIC IMPORTED GLOBAL)
set_target_properties(ccmath_mpfr_local PROPERTIES
        IMPORTED_LOCATION "${mpfr_archive}"
        INTERFACE_INCLUDE_DIRECTORIES "${mpfr_prefix}/include")
add_dependencies(ccmath_mpfr_local ccmath_build_mpfr)

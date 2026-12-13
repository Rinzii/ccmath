cmake_minimum_required(VERSION 3.20)

set(objects
    pow.lo powf.lo pow_data.lo powf_data.lo exp_data.lo exp2f_data.lo
    sin.lo sinf.lo cos.lo cosf.lo __sin.lo __sindf.lo __cos.lo __cosdf.lo
    __rem_pio2.lo __rem_pio2f.lo __rem_pio2_large.lo floor.lo scalbn.lo
    __math_invalid.lo __math_invalidf.lo __math_oflow.lo __math_oflowf.lo
    __math_uflow.lo __math_uflowf.lo __math_xflow.lo __math_xflowf.lo
    x86_64/sqrt.lo x86_64/sqrtf.lo x86_64/fabs.lo)
list(TRANSFORM objects PREPEND "obj/src/math/")
execute_process(
    COMMAND "${make}" -j2 ARCH=x86_64 "CC=${compiler}" CFLAGS=-O3 ${objects}
    COMMAND_ERROR_IS_FATAL ANY)

get_filename_component(directory "${library}" DIRECTORY)
file(MAKE_DIRECTORY "${directory}")
configure_file(COPYRIGHT "${directory}/COPYRIGHT" COPYONLY)
file(WRITE "${directory}/exports.map"
    "{ global: pow; powf; sqrt; sqrtf; sin; sinf; cos; cosf; local: *; };\n")
execute_process(
    COMMAND "${compiler}" -nostdlib -shared -Wl,--no-undefined -Wl,-Bsymbolic-functions
        "-Wl,--version-script=${directory}/exports.map" -o "${library}" ${objects}
    COMMAND_ERROR_IS_FATAL ANY)

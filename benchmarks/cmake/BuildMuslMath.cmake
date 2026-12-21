cmake_minimum_required(VERSION 3.20)

file(WRITE bench.mk [=[
math-only: $(filter obj/src/math/%.lo obj/src/fenv/%.lo,$(LOBJS))
	@printf "%s\n" $^ > math-objects
]=])
execute_process(
    COMMAND "${make}" -f Makefile -f bench.mk -j2 "ARCH=${arch}" "CC=${compiler}" CFLAGS=-O3 math-only
    COMMAND_ERROR_IS_FATAL ANY)

get_filename_component(directory "${library}" DIRECTORY)
file(MAKE_DIRECTORY "${directory}")
configure_file(COPYRIGHT "${directory}/COPYRIGHT" COPYONLY)

set(exports)
foreach (op IN ITEMS acos asin atan atan2 cbrt ceil copysign cos exp exp2 expm1 fabs fdim floor fma fmax fmin fmod
    frexp hypot ilogb ldexp lgamma log log10 log1p log2 logb modf nan nearbyint nextafter nexttoward pow remainder
    remquo rint round scalbln scalbn sin sqrt tan tgamma trunc)
    string(APPEND exports " ${op}; ${op}f; ${op}l;")
endforeach ()

file(WRITE "${directory}/exports.map" "{ global:${exports} local: *; };\n")
execute_process(
    COMMAND "${compiler}" -nostdlib -shared -Wl,--no-undefined -Wl,-Bsymbolic-functions
        "-Wl,--version-script=${directory}/exports.map" -o "${library}" @math-objects -lgcc
    COMMAND_ERROR_IS_FATAL ANY)

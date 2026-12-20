cmake_minimum_required(VERSION 3.20)

file(GLOB sources "math/*.c")
get_filename_component(directory "${library}" DIRECTORY)
file(MAKE_DIRECTORY "${directory}")
configure_file(LICENSE "${directory}/LICENSE" COPYONLY)
if (APPLE)
    set(options -DUSE_GLIBC_ABI=0 -dynamiclib)
else ()
    set(options -shared -Wl,--no-undefined -Wl,-Bsymbolic-functions)
endif ()

execute_process(
    COMMAND "${compiler}" -std=c99 -O3 -fPIC -frounding-math -fexcess-precision=standard
        -fno-stack-protector -ffp-contract=fast -fno-math-errno -Imath/include
        ${options} -o "${library}" ${sources} -lm
    COMMAND_ERROR_IS_FATAL ANY)

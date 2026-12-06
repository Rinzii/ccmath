ccm_add_headers(
        compiler.hpp
        errno_constants.hpp
        freestanding.hpp
        long_double_format.hpp
        powl_policy.hpp
        type_support.hpp
)

add_subdirectory(arch)
add_subdirectory(builtin)
add_subdirectory(platform)

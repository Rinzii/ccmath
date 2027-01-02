cmake_minimum_required(VERSION 3.20)
project(ccmath_softfloat LANGUAGES C CXX)

include(FetchContent)
include("${CMAKE_CURRENT_LIST_DIR}/../ArchiveOptions.cmake")

# A SoftFloat revision can predate its existing objects.
ccmath_archive_options(softfloat archive_options)
FetchContent_Declare(berkeley_softfloat
        ${archive_options})
FetchContent_MakeAvailable(berkeley_softfloat)

set(src "${berkeley_softfloat_SOURCE_DIR}/source")
set(specialize "${src}/8086-SSE")
add_library(ccmath_softfloat STATIC
        "../../shared/oracle/softfloat_reference.cpp"
        "${src}/extF80_to_f128.c"
        "${src}/f128_to_extF80.c"
        "${src}/s_lt128.c"
        "${src}/s_le128.c"
        "${src}/s_eq128.c"
        "${specialize}/softfloat_raiseFlags.c"
        "${src}/softfloat_state.c"
        "${src}/f32_to_f64.c"
        "${src}/f64_to_f32.c"
        "${src}/s_approxRecipSqrt_1Ks.c"
        "${src}/s_approxRecipSqrt32_1.c"
        "${src}/s_approxRecip_1Ks.c"
        "${src}/s_approxRecip32_1.c"
        "${src}/s_countLeadingZeros8.c"
        "${src}/s_countLeadingZeros16.c"
        "${src}/s_countLeadingZeros32.c"
        "${src}/s_countLeadingZeros64.c"
        "${src}/s_shiftRightJam32.c"
        "${src}/s_shiftRightJam64.c"
        "${src}/s_shortShiftRightJam64.c"
        "${src}/s_shortShiftLeft128.c"
        "${src}/s_shortShiftRightJam128.c"
        "${src}/s_shiftRightJam128.c"
        "${src}/s_add128.c"
        "${src}/s_sub128.c"
        "${src}/s_mul64To128.c"
        "${src}/s_mul64ByShifted32To128.c"
        "${src}/s_mul128By32.c"
        "${src}/s_mul128To256M.c"
        "${src}/s_shortShiftRight128.c"
        "${src}/s_shortShiftRightJam64Extra.c"
        "${src}/s_shiftRightJam64Extra.c"
        "${src}/s_shortShiftRightJam128Extra.c"
        "${src}/s_shiftRightJam128Extra.c"
        "${src}/s_shiftRightJam256M.c"
        "${src}/s_add256M.c"
        "${src}/s_sub256M.c")

function(add_softfloat_format prefix type)
    foreach (op IN ITEMS add sub mul div rem sqrt roundToInt)
        target_sources(ccmath_softfloat PRIVATE "${src}/${prefix}_${op}.c")
    endforeach ()

    if (NOT prefix STREQUAL "extF80")
        target_sources(ccmath_softfloat PRIVATE "${src}/${prefix}_mulAdd.c" "${src}/s_mulAdd${type}.c")
    endif ()

    target_sources(ccmath_softfloat PRIVATE
            "${src}/s_addMags${type}.c"
            "${src}/s_subMags${type}.c"
            "${src}/s_normSubnormal${type}Sig.c"
            "${src}/s_normRoundPackTo${type}.c"
            "${src}/s_roundPackTo${type}.c"
            "${specialize}/s_commonNaNTo${type}UI.c"
            "${specialize}/s_${prefix}UIToCommonNaN.c"
            "${specialize}/s_propagateNaN${type}UI.c")
endfunction()

add_softfloat_format(f32 F32)
add_softfloat_format(f64 F64)
add_softfloat_format(extF80 ExtF80)
add_softfloat_format(f128 F128)

target_compile_features(ccmath_softfloat PRIVATE c_std_11 cxx_std_17)
target_compile_definitions(ccmath_softfloat PRIVATE SOFTFLOAT_FAST_INT64 SOFTFLOAT_FAST_DIV64TO32 SOFTFLOAT_ROUND_ODD)
if (CMAKE_C_BYTE_ORDER STREQUAL "LITTLE_ENDIAN")
    target_compile_definitions(ccmath_softfloat PRIVATE LITTLEENDIAN=1)
endif ()
target_include_directories(ccmath_softfloat SYSTEM INTERFACE "${src}/include")
target_include_directories(ccmath_softfloat PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${src}/include" "${specialize}")

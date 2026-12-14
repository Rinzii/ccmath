# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

include("${CMAKE_CURRENT_LIST_DIR}/../first_reduction/source.cmake")
read_header(powdata "${pow_dir}/powf_data.hpp")

check_operations(pow "fast exponential"
    "pow_fast_reconstruct("
    "z = lo6_hi + y6_log2_x.lo;"
    "z_lo = (lo6_hi - z) + y6_log2_x.lo;"
    "z_abs < 0x1.0p-200 && z_abs != 0.0"
    "w = types::exact_mult(POW_FAST_EXP2_C1.hi, z);"
    "a = pow_madd(z, POW_FAST_EXP2_COEFFS[1], POW_FAST_EXP2_COEFFS[0]);"
    "b = pow_madd(z, POW_FAST_EXP2_COEFFS[3], POW_FAST_EXP2_COEFFS[2]);"
    "c = pow_madd(z2, POW_FAST_EXP2_COEFFS[4], b);"
    "pv = pow_madd(z2, c, a);"
    "s = pow_madd(z2, pv, w.lo);")

check_operations(pow "fast acceptance"
    "err = r_hi * eps;"
    "lower = r_hi + (r_lo - err);"
    "upper = r_hi + (r_lo + err);"
    "accepted = lower == upper;"
    "return upper * exp2_hi_val;")

check_operations(pow "near one"
    "scaled = types::exact_mult(y6, u);"
    "eps = pow_madd(second_order, 0x1p-54, 0x1p-63);"
    "pow_fast_reconstruct(types::exact_add(head.hi, low), eps, sign, accepted)"
    "is_pow_near_one(base, exp) && (pow_uses_runtime_fma() || support::fenv::get_rounding_mode() == CCM_FE_TONEAREST)")

check_operations(pow "fast logarithm and error bound"
    "dx_c0 = types::exact_mult(POW_LOG2_COEFFS[0], dx);"
    "log2_x_lo = pow_madd(dx2, p, dx_c0.lo + log2_r.mid);"
    "y6_log2_x = types::exact_mult(y6, log2_x.hi);"
    "y6_log2_x.lo = pow_madd(y6, log2_x.lo, y6_log2_x.lo);"
    "eps = pow_madd(y6_abs, POW_FAST_ERR_PER_Y6, POW_FAST_ERR_BASE);"
    "y6_abs < POW_FAST_Y6_LIMIT && (pow_uses_runtime_fma() || support::fenv::get_rounding_mode() == CCM_FE_TONEAREST)"
    "pow_fast_reconstruct(y6_log2_x, eps, sign, accepted)"
    "if constexpr (FastOnly)" "if (dd == 0.0)" "return {};")

# Only C++ numeric literals may reach a proof template or Sollya's parse().
set(literal "[+-]?(0x[0-9a-fA-F]+(\\.[0-9a-fA-F]*)?[pP][+-]?[0-9]+|(0|[1-9][0-9]*)(\\.0+)?)")
function(initializer header name count)
    set(extent "")
    if (name STREQUAL "LOG2_R_TD" OR name STREQUAL "EXP2_MID1")
        math(EXPR rows "${count} / 3")
        set(extent "\\[ *${rows} *\\]")
    elseif (count GREATER 1 AND NOT name STREQUAL "POW_FAST_EXP2_C1")
        set(extent "\\[ *${count} *\\]")
    endif ()
    string(REGEX MATCH " ${name} *${extent} *= *([^;]+);" declaration "${${header}}")
    if(NOT declaration)
        message(FATAL_ERROR "Missing initializer: ${name}")
    endif()
    string(STRIP "${CMAKE_MATCH_1}" body)
    if(count GREATER 1)
        if(NOT body MATCHES "^\\{(.*)\\}$")
            message(FATAL_ERROR "Expected braced initializer: ${name}")
        endif()
        set(body "${CMAKE_MATCH_1}")
    endif()
    if(name STREQUAL "LOG2_R_TD" OR name STREQUAL "EXP2_MID1")
        set(ws "[ \t\r\n]*")
        set(row "(types::)?TripleDouble${ws}\\{[^,{}]+,[^,{}]+,[^,{}]+\\}")
        string(REGEX REPLACE "${row}" "row" shape "${body}")
        string(REGEX REPLACE "[ \t\r\n]+" "" shape "${shape}")
        if(NOT shape MATCHES "^row(,row)*,?$")
            message(FATAL_ERROR "Invalid triple or nonliteral in ${name}")
        endif()
        string(REGEX REPLACE "(types::)?TripleDouble[ \t\r\n]*\\{|\\}" "" body "${body}")
    endif()
    string(REGEX REPLACE ",[ \t\r\n]*$" "" body "${body}")
    string(REPLACE "," ";" items "${body}")
    set(values)
    foreach(token IN LISTS items)
        string(STRIP "${token}" token)
        if(NOT token MATCHES "^${literal}$")
            message(FATAL_ERROR "Expected a numeric literal in ${name}, got '${token}'")
        endif()
        list(APPEND values "${token}")
    endforeach()
    list(LENGTH values n)
    if(NOT n EQUAL count)
        message(FATAL_ERROR "${name}: expected ${count} numbers, found ${n}")
    endif()
    set(${name} "${values}" PARENT_SCOPE)
endfunction()
initializer(pow POW_LOG2_COEFFS 7)
initializer(pow POW_FAST_EXP2_C1 2)
initializer(pow POW_FAST_EXP2_COEFFS 5)
initializer(pow POW_FAST_ERR_BASE 1)
initializer(pow POW_FAST_ERR_PER_Y6 1)
initializer(pow POW_FAST_Y6_LIMIT 1)
initializer(common RD 128)
initializer(common CD 128)
initializer(powdata LOG2_R_TD 384)
initializer(common EXP2_MID1 192)

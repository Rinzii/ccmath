# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
cmake_minimum_required(VERSION 3.18)
# Runtime binary64, gradual underflow, each exact_fma correctly fused in the active
# mode and no reassociation. The full composition uses the FMA exact_mult route.
# The first reduction and nearest/split prerequisites replay in exp_residual.
# No exception, signed-zero or correct-rounding theorem is asserted here.
set(here "${CMAKE_CURRENT_LIST_DIR}")
get_filename_component(root "${here}/../../../../.." ABSOLUTE)
include("${here}/../exp_residual/source.cmake")
include("${here}/../exp_residual/domain.cmake")

check_operations(dd quick_mult
    "exact_mult(a.hi, b.hi)"
    "exact_fma(a.hi, b.lo, r.lo)"
    "exact_fma(a.lo, b.hi, t1)"
    "r.lo = t2;")

check_operations(pow "second logarithm reduction"
    "nearest_integer(support::multiply_add(dx, 0x1.0p14, 0x1.0p6))"
        "R2[static_cast<std::size_t>(idx2)]"
    "dx2_hi = r2_prod.hi - 1.0;"
    "dx2 = types::exact_add(dx2_hi, r2_prod.lo);"
    "compensated_horner<4>(dx2, POW_DD_LOG2P_COEFFS)"
    "log2_1p = quick_mult(dx2, p);"
    "log2_x_mid{lr.mid, lr.lo}"
    "log2_r2_dd{lr2.lo, lr2.hi}"
    "hi_dd = types::exact_add(e_x, lr.hi);")

check_operations(pow "subnormal unit encoding"
    "units = static_cast<std::int64_t>(hi + lo);"
    "magnitude = support::bit_cast<double>(static_cast<std::uint64_t>(units));"
    "return neg ? -magnitude : magnitude;")

check_operations(pow "exponential reconstruction"
    "rr = quick_mult(exp2_hm, pp);"
    "round_pair({rr.hi, rr.lo - error}) != pow_kernel_detail::round_pair({rr.hi, rr.lo + error})"
    "collapsed = pow_kernel_detail::round_pair(rr);"
    "result = collapsed * scale;"
    "round_subnormal_units(rr.hi * scale_to_units, rr.lo * scale_to_units, neg, support::fenv::get_rounding_mode())")

# The DD bounds apply when the kernel calls pow_double_double, not when it uses the scaled fractional seed.
check_operations(pow "accurate fallback"
    "if (!clamped)"
    "if (small_fraction && scale != 1.0 && dd == 0.0"
    "if (dd == 0.0)"
    "dd = pow_double_double(idx_x, dx, m_x, static_cast<double>(e_x), y6, sign, scale, !small_fraction);")

source_array(powdata DoubleDouble LOG2_R2_DD 193)
source_array(common double R2 193)
source_array(pow DoubleDouble POW_DD_LOG2P_COEFFS 6)

set(limb "0x([0-9a-fA-F]+)ULL")
if(NOT pow MATCHES "constexpr Wide ln2 *[{] *types::Sign::POS, *-256, *types::UInt<256>[{][{]${limb}, *${limb}, *${limb}, *${limb}[}][}][}]")
    message(FATAL_ERROR "Missing wide ln2 limbs")
endif()
set(wide_ln2 "0x${CMAKE_MATCH_4}${CMAKE_MATCH_3}${CMAKE_MATCH_2}${CMAKE_MATCH_1}p-256")
if(NOT pow MATCHES "constexpr int error_log2_ulps *= *([0-9]+);")
    message(FATAL_ERROR "Missing pow_wide rounding margin")
endif()
set(wide_margin "${CMAKE_MATCH_1}")
read_header(dyadic __internal/types/dyadic_float.hpp)
check_operations(dyadic "wide reciprocal"
    "template <size_t Bits, size_t StartBits = 32>"
    "approx_reciprocal(const DyadicFloat<Bits> & a)"
    "static_cast<std::uint64_t>(0xFFFFFFFFFFFFFFFFULL) / static_cast<std::uint64_t>(a.mantissa >> (Bits - StartBits))"
    "ok_bits = StartBits - 1;"
    "while (ok_bits < Bits)"
    "x = quick_mul(x, quick_sub(two, quick_mul(a, x)));"
    "ok_bits = (2 * ok_bits) - 1;")
check_operations(pow "wide power interval"
    "using Wide = types::DyadicFloat<256>;"
    "if (mantissa >= 1.5)"
    "mantissa *= 0.5;"
    "++exponent;"
    "offset = multiply_add(Wide{static_cast<double>(exponent)}, Wide{y}, Wide{-static_cast<double>(scale)});"
    "quick_mul(offset, ln2)"
    "quick_mul(Wide{mantissa - 1.0}, approx_reciprocal(quick_add(Wide{mantissa}, Wide{1.0})))"
    "square = quick_mul(z, z);"
    "for (unsigned k = 3; k <= 113; k += 2)"
    "term = quick_mul(term, square);"
    "if (term.exponent < z.exponent - 256)"
    "quotient.mantissa.div_uint_half_times_pow_2(k, 0);"
    "sum = quick_add(sum, quotient.normalize());"
    "remainder = multiply_add(Wide{2.0 * y}, sum, remainder);"
    "remainder.get_unbiased_exponent() < -32"
    "squarings = tiny ? 0 : 16;"
    "mul_pow_2(remainder, -squarings)"
    "Wide power{1.0};"
    "for (unsigned k = tiny ? 7U : 16U; k > 0; --k)"
    "power = quick_mul(power, reduced);"
    "power.mantissa.div_uint_half_times_pow_2(k, 0);"
    "power = quick_add(Wide{1.0}, power.normalize());"
    "for (int i = 0; i < squarings; ++i)"
    "power = quick_mul(power, power);"
    "power.exponent += scale;"
    "if (final_rounding)"
    "constexpr int error_log2_ulps = ${wide_margin};"
    "error{types::Sign::POS, power.exponent + error_log2_ulps, types::UInt<256>{1}}"
    "lower(quick_sub(power, error).generic_as<T, false>())"
    "upper(quick_add(power, error).generic_as<T, false>())"
    "lower.uintval() != upper.uintval()")
if(SMOKE)
    return()
endif()

include("${here}/../native_replay/common.cmake")
list(JOIN RD "," reciprocal)
list(JOIN LOG2_R_TD "," logrows)
list(JOIN POW_LOG2_COEFFS "," fast_coeffs)
set(exp_bounds 2 -5 -13 -21 -29 -38 -47 -57 -66 -76)
list(JOIN exp_bounds "," exp_limbs)
list(JOIN EXP2_MID1 "," exp_rows)
replay_run(sollya --noprompt --warnonstderr "${here}/tables.sollya" --args "${R2}" "${LOG2_R2_DD}" "${POW_DD_LOG2P_COEFFS}" "${reciprocal}" "${logrows}" "${fast_coeffs}" "${exp_rows}" "${POW_DD_EXP2_COEFFS}" "${exp_limbs}" "${zmax}" "${wide_ln2}" "${POW_FAST_ERR_BASE}" "${POW_FAST_Y6_LIMIT}" "${wide_margin}")
if(NOT output MATCHES "(^|\n)PASS accurate tables$")
    message(FATAL_ERROR "${output}")
endif()
message(STATUS "${output}")
replay_run(sollya --noprompt --warnonstderr "${here}/subnormal_reference.sollya")
if(NOT output MATCHES "(^|\n)PASS least subnormal rounds up in nearest$")
    message(FATAL_ERROR "${output}")
endif()
message(STATUS "${output}")
replay_run(${cxx} -O2 -frounding-math -ffp-contract=off -fno-builtin "${here}/subnormal_witness.cpp" -o subnormal_witness)
replay_run("${work}/subnormal_witness")
message(STATUS "${output}")

function(goal name tag)
    configure_file("${here}/${name}.g.in" "${work}/${name}-${tag}.g" @ONLY)
endfunction()
function(add_stage tag A B L H Q G E)
    goal(add ${mode}-${tag})
endfunction()
function(reduce tag rmin rmax V Q H L E)
    goal(second ${mode}-${tag})
    goal(log_product ${mode}-${tag})
endfunction()
function(compare tag err poly low delta)
    goal(compare ${tag})
endfunction()
function(norm tag H O)
    goal(normalize ${mode}-${tag})
endfunction()
function(product tag ymin ymax delta tail F)
    if(NOT tag STREQUAL "tiny" AND NOT tag STREQUAL "0" AND mode STREQUAL "ne")
        goal(bin ${tag})
    endif()
    goal(product ${mode}-${tag})
endfunction()
compare(general 1b-40 1b-55 1b-41 1b-38)
compare(near 1b-74 1b-75 1b-74 1b-70)
string(REPLACE "," ";" exp_coeffs "${POW_DD_EXP2_COEFFS}")
# The exponent ceilings include room for the preceding rounded Horner result.
function(exp_stage index)
    math(EXPR i "2*${index}")
    math(EXPR j "${i}+1")
    list(GET exp_coeffs ${i} C)
    list(GET exp_coeffs ${j} K)
    list(GET exp_bounds ${index} eh)
    math(EXPR next "${index}+1")
    list(GET exp_bounds ${next} bh)
    math(EXPR q "${bh}-50")
    math(EXPR l "${eh}-50")
    math(EXPR e "${eh}-99")
    set(B 1b${bh})
    set(Q 1b${q})
    set(H 1b${eh})
    set(hmin -${H})
    set(L 1b${l})
    set(E 1b${e})
    if(index EQUAL 0)
        set(hmin 0.98)
        set(H 1.02)
    endif()
    goal(exp_step ${mode}-${index})
endfunction()
function(reconstruction k)
    # k <= floor(hm/64) < k+16. A bounds |e_hi| and C bounds |e_lo|.
    math(EXPR e "${k}+16")
    foreach(pair "A;0" "C;-53" "E;-96" "H;1" "L;-46" "R;-50")
        list(GET pair 0 var)
        list(GET pair 1 delta)
        math(EXPR bound "${e}+${delta}")
        set(${var} 1b${bound})
    endforeach()
    goal(reconstruct ${mode}-${k})
endfunction()
function(normal_scale scale lower upper)
    goal(normal_scale ${mode}-${scale})
endfunction()
file(COPY "${here}/argument.g" "${here}/subnormal_tie.g" "${here}/large_y.g" "${here}/index_grid.g" DESTINATION "${work}")
foreach(mode ne up dn zr)
    set(lower 0)
    set(upper 192)
    set(offset 3b51)
    set(dmin -1)
    set(dmax 1)
    if(mode STREQUAL "ne")
        set(dmin -0.5)
        set(dmax 0.5)
    endif()
    configure_file("${here}/../exp_residual/nearest.g.in" "${work}/nearest-index-${mode}.g" @ONLY)
    set(upper 37000)
    configure_file("${here}/../exp_residual/nearest.g.in" "${work}/nearest-exp-positive-${mode}.g" @ONLY)
    set(lower -37000)
    set(upper 0)
    configure_file("${here}/../exp_residual/nearest.g.in" "${work}/nearest-exp-negative-${mode}.g" @ONLY)
    configure_file("${here}/../exp_residual/split.g.in" "${work}/exp-split-${mode}.g" @ONLY)
    goal(index ${mode})
    reduce(general 0.99 1.01 1b-14 1b-65 1b-13 1b-62 1b-108)
    reduce(near 1 1 1b-25 0 1b-24 1b-73 1b-121)
    goal(base_sum ${mode})
    goal(scale_y ${mode})
    goal(scaled_sqrt ${mode})
    set(grid -158)
    foreach(block "0;2" "8;256" "3;8")
        list(GET block 0 depth)
        list(GET block 1 shift)
        while(depth GREATER 0)
            math(EXPR next_grid "${grid}-53")
            goal(scaled_product ${mode}-${shift}-${depth})
            set(grid ${next_grid})
            math(EXPR depth "${depth}-1")
        endwhile()
        math(EXPR next_grid "${grid}-${shift}")
        goal(scaled_normalize ${mode}-${shift})
        set(grid ${next_grid})
    endforeach()
    goal(gate ${mode})
    # Adding a zero DD on either side leaves just one normalization of its two words.
    norm(first 1b-24 1b-23)
    norm(second 1b-23 1b-22)
    foreach(i RANGE 0 8)
        exp_stage(${i})
    endforeach()
    goal(shift ${mode})
    foreach(shift -32768 32768)
        goal(subtract ${mode}-${shift})
    endforeach()
    # |shifted high| <= 37000 gives |hm| <= 37001, hence -579 <= (hm >> 6) <= 578.
    foreach(k RANGE -592 576 16)
        reconstruction(${k})
    endforeach()
    normal_scale(1b512 1b-580 1b511)
    normal_scale(1b-512 1b-510 1b580)
    product(tiny 0 1 1b-38 1b-39 1077)
    foreach(k RANGE 0 40 8)
        math(EXPR end "${k}+8")
        if(end GREATER 44)
            set(end 44)
        endif()
        if(k EQUAL 0)
            set(F 1077)
        else()
            set(F 70000b-${k})
        endif()
        product(${k} 1b${k} 1b${end} 1b-38 1b-39 ${F})
    endforeach()
    foreach(k RANGE 44 68 8)
        math(EXPR end "${k}+8")
        if(end GREATER 69)
            set(end 69)
        endif()
        product(${k} 1b${k} 1b${end} 1b-70 1b-72 70000b-${k})
    endforeach()
    goal(second_dekker ${mode})
    set(cmin 0.125)
    set(cmax 1.5)
    goal(log_step ${mode}-positive)
    set(cmin -1.5)
    set(cmax -0.125)
    goal(log_step ${mode}-negative)
    add_stage(table 1b-6 1b-21 1b-60 1b-5 1b-57 1b-55 1b-69)
    add_stage(low 1b-5 1b-5 1b-56 1b-3 1b-55 1b-53 1b-55)
    add_stage(head 1076 0.125 1b-55 1077 1b-41 1b-40 1b-54)
    add_stage(reverse 0.125 1076 1b-55 1077 1b-41 1b-39 1b-41)
    foreach(inner "" rnd)
        goal(near_fast ${mode}-${inner})
        goal(fast_head ${mode}-${inner})
    endforeach()
    foreach(inner "" r)
        goal(fast_step ${mode}-${inner})
    endforeach()
endforeach()
replay_run("${CMAKE_COMMAND}" -P "${root}/tools/proofs/check.cmake" "${work}")
message(STATUS "Binary64 FMA accurate log, recomputed residual, DD exp reconstruction and interior scaling: PASS; least-subnormal nearest-rounding witness verified")
file(REMOVE_RECURSE "${work}")

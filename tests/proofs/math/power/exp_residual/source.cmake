# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
include("${CMAKE_CURRENT_LIST_DIR}/../fast/source.cmake")
read_header(nearest __internal/support/fp/nearest_integer.hpp)
read_header(bits __internal/support/fp/fp_bits.hpp)
source_array(pow DoubleDouble POW_DD_EXP2_COEFFS 10)

check_operations(dd exact_mult
    "exact_mult(double a, double b)"
    "r.hi = a * b;"
    "r.lo = exact_fma(a, b, -r.hi);"
    "return dekker_mult(a, b);")

check_operations(nearest nearest_integer CONSECUTIVE
    "nearest_integer(double x) { double offset = 0x1.8p52;"
    "if (CCM_UNLIKELY(!(x >= -0x1p51 && x <= 0x1p51))) {"
    "if (!(x < 0x1p52 && x > -0x1p52)) { return x; }"
    "offset = x < 0.0 ? -0x1.0p52 : 0x1.0p52; }"
    "return nearest_integer_with_offset(x, offset); }")

check_operations(nearest nearest_integer_with_offset CONSECUTIVE
    "nearest_integer_with_offset(T x, T offset) { const T r = narrow_eval(x + offset) - offset;"
    "#ifdef CCM_MATH_HAS_ASSUME_ROUND_NEAREST_ONLY if constexpr (has_excess_precision<T>) #endif {"
    "if (!is_constant_evaluated() && CCM_UNLIKELY(FPBits<T>::abs_value(x - r) >= T{0.5})) {"
    "if (x > r + T{0.5}) { return r + T{1}; }"
    "if (x < r - T{0.5}) { return r - T{1}; }"
    "} } return r; }")

check_operations(bits abs_value
    "abs_value(T x) {"
    "if constexpr (get_fp_type<T>() == FPType::eBinary64) {"
    "if (!is_constant_evaluated()) {"
    "return static_cast<T>(_mm_cvtsd_f64(_mm_andnot_pd(_mm_set_sd(-0.0), _mm_set_sd(static_cast<double>(x)))));"
    "} } #endif return bit_cast<T>(bit_cast<storage_type>(x) & BASE::exponent_significand_mask); }")

check_operations(pow "accurate residual"
    "y6_log2_x = quick_mult(y6, log2_x);"
    "hm = support::fp::nearest_integer(y6_log2_x.hi);"
    "lo6_hi = y6_log2_x.hi - hm;"
    "lo6 = types::exact_add(lo6_hi, y6_log2_x.lo);"
    "compensated_horner<6>(lo6, POW_DD_EXP2_COEFFS)")

check_operations(pow "clamp fallthrough"
    "if (!clamped)" "return dd;"
    "hm = support::fp::nearest_integer(y6_log2_x.hi);"
    "lo6_hi = y6_log2_x.hi - hm;"
    "lo6 = lo6_hi + y6_log2_x.lo;")

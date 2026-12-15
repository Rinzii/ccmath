# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
include("${CMAKE_CURRENT_LIST_DIR}/../fast/source.cmake")
read_header(nearest __internal/support/fp/nearest_integer.hpp)
source_array(pow DoubleDouble POW_DD_EXP2_COEFFS 10)

check_operations(dd exact_mult
    "exact_mult(double a, double b)"
    "r.hi = a * b;"
    "r.lo = exact_fma(a, b, -r.hi);"
    "return dekker_mult(a, b);")

check_operations(nearest nearest_integer
    "nearest_integer(double x)"
    "offset = 0x1.8p52;"
    "r = (x + offset) - offset;"
    "diff = x - r;"
    "diff > round_threshold" "return r + round_increment;"
    "diff < -round_threshold" "return r - round_increment;")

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

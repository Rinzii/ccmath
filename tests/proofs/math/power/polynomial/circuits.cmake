# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
# Match the polynomial evaluation order in the headers.
set(nearest "support::is_constant_evaluated() && support::fenv::configured_rounding_mode == CCM_FE_TONEAREST")
check_operations(pow pow_madd CONSECUTIVE
        "pow_madd(double x, double y, double z)"
        "{ return Bounded || (${nearest}) ? (x * y) + z : support::multiply_add(x, y, z); }")
check_operations(pow pow_quadratic CONSECUTIVE
        "pow_quadratic(double x, double c0, double c1, double c2)"
        "{ return ${nearest} ? x * (x * c2 + c1) + c0 : support::polyeval(x, c0, c1, c2); }")

check_operations(pow pow_quintic CONSECUTIVE
        "template <std::size_t First = 0, bool Bounded = false>"
        "pow_quintic(double x, double x2,"
        "const double c0 = pow_madd<Bounded>(x, coeffs[First + 1], coeffs[First]);"
        "const double c1 = pow_madd<Bounded>(x, coeffs[First + 3], coeffs[First + 2]);"
        "const double c2 = pow_madd<Bounded>(x, coeffs[First + 5], coeffs[First + 4]);"
        "if constexpr (Bounded) return c0 + x2 * (c1 + x2 * c2);"
        "return pow_quadratic(x2, c0, c1, c2);")

check_operations(pow "binary64 logarithm" CONSECUTIVE
        "dx_c0 = types::exact_mult(POW_LOG2_COEFFS[0], dx);"
        "const double dx2 = dx * dx;"
        "const double p = pow_quintic<1>(dx, dx2, POW_LOG2_COEFFS);")
check_operations(pow "binary64 exponential" CONSECUTIVE
        "const double lo6_sqr = lo6 * lo6;"
        "const double d0 = support::multiply_add(lo6, POW_EXP2_COEFFS[2], POW_EXP2_COEFFS[1]);"
        "const double d1 = support::multiply_add(lo6, POW_EXP2_COEFFS[4], POW_EXP2_COEFFS[3]);"
        "const double pp = support::polyeval(lo6_sqr, d0, d1, POW_EXP2_COEFFS[5]);")
check_operations(powf "binary32 logarithm" CONSECUTIVE
        "const double dx2 = dx * dx;"
        "const double p = pow_quintic(dx, dx2, powf_log::COEFFS);")
check_operations(powf "binary32 exponential" CONSECUTIVE
        "const double lo6_sqr = lo6 * lo6;"
        "const double pp = pow_quintic(lo6, lo6_sqr, POW_EXP2_COEFFS);")

check_operations(pow compensated_horner CONSECUTIVE
        "compensated_horner(const types::DoubleDouble & x,"
        "double tail = coeffs[N - 1].hi;"
        "i = N - 1; i > Tail; --i"
        "tail = support::multiply_add(x.hi, tail, coeffs[i - 1].hi);"
        "DoubleDouble p{tail, 0.0};"
        "i = Tail; i > 0; --i"
        "c = coeffs[i - 1];"
        "product = types::quick_mult(x, p);"
        "sum = types::exact_add(c.hi, product.hi);"
        "p = {sum.hi, sum.lo + (c.lo + product.lo)};"
        "return p;")
check_operations(pow "double-double polynomials"
        "p = pow_kernel_detail::compensated_horner<4>(dx2, POW_DD_LOG2P_COEFFS);"
        "pp = pow_kernel_detail::compensated_horner<6>(lo6, POW_DD_EXP2_COEFFS);")

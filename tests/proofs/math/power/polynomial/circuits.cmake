# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
# Match the polynomial evaluation order in the headers.
function(circuit header fragment)
    string(REGEX REPLACE "[ \r\t\n]+" "" code "${${header}}")
    string(REGEX REPLACE "[ \r\t\n]+" "" expected "${fragment}")
    string(FIND "${code}" "${expected}" match)
    if(match EQUAL -1)
        message(FATAL_ERROR "Review the ${header} polynomial certificate: source changed at\n${fragment}")
    endif()
endfunction()

circuit(pow [=[
    constexpr double pow_madd(double x, double y, double z) noexcept
    {
        return support::is_constant_evaluated() && support::fenv::configured_rounding_mode == CCM_FE_TONEAREST ? (x * y) + z
                                                                                                            : support::multiply_add(x, y, z);
    }

    [[nodiscard]] constexpr double pow_quadratic(double x, double c0, double c1, double c2) noexcept
    {
        return support::is_constant_evaluated() && support::fenv::configured_rounding_mode == CCM_FE_TONEAREST ? x * (x * c2 + c1) + c0
                                                                                                            : support::polyeval(x, c0, c1, c2);
    }
]=])
circuit(pow [=[
    const double lo6_sqr = lo6 * lo6;
    const double d0 = support::multiply_add(lo6, POW_EXP2_COEFFS[2], POW_EXP2_COEFFS[1]);
    const double d1 = support::multiply_add(lo6, POW_EXP2_COEFFS[4], POW_EXP2_COEFFS[3]);
    const double pp = support::polyeval(lo6_sqr, d0, d1, POW_EXP2_COEFFS[5]);
]=])
circuit(powf [=[
    const double lo6_sqr = lo6 * lo6;
    const double d0 = pow_madd(lo6, EXP2_COEFFS[1], EXP2_COEFFS[0]);
    const double d1 = pow_madd(lo6, EXP2_COEFFS[3], EXP2_COEFFS[2]);
    const double d2 = pow_madd(lo6, EXP2_COEFFS[5], EXP2_COEFFS[4]);
    const double pp = pow_quadratic(lo6_sqr, d0, d1, d2);
]=])
circuit(pow [=[
    const double dx2 = dx * dx;
    const double c0 = pow_madd(dx, POW_LOG2_COEFFS[2], POW_LOG2_COEFFS[1]);
    const double c1 = pow_madd(dx, POW_LOG2_COEFFS[4], POW_LOG2_COEFFS[3]);
    const double c2 = pow_madd(dx, POW_LOG2_COEFFS[6], POW_LOG2_COEFFS[5]);
    const double p = pow_quadratic(dx2, c0, c1, c2);
]=])
circuit(powf [=[
    const double dx2 = dx * dx;
    const double c0 = pow_madd(dx, COEFFS[1], COEFFS[0]);
    const double c1 = pow_madd(dx, COEFFS[3], COEFFS[2]);
    const double c2 = pow_madd(dx, COEFFS[5], COEFFS[4]);
    const double p = pow_quadratic(dx2, c0, c1, c2);
]=])
circuit(pow [=[
    double tail = coeffs[N - 1].hi;
    for (std::size_t i = N - 1; i > Tail; --i)
    {
        tail = support::multiply_add(x.hi, tail, coeffs[i - 1].hi);
    }

    types::DoubleDouble p{tail, 0.0};
    for (std::size_t i = Tail; i > 0; --i)
    {
        const auto & c = coeffs[i - 1];
        const auto product = types::quick_mult(x, p);
        const auto sum = types::exact_add(c.hi, product.hi);
        p = {sum.hi, sum.lo + (c.lo + product.lo)};
    }

    return p;
]=])
circuit(pow [=[
    pow_kernel_detail::compensated_horner<4>(dx2, POW_DD_LOG2P_COEFFS);
]=])
circuit(pow [=[
    pow_kernel_detail::compensated_horner<6>(lo6, POW_DD_EXP2_COEFFS);
]=])

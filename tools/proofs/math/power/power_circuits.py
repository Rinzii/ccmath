# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

from functools import lru_cache

from cpp_circuit import Circuit, pattern, projections, shape
from cpp_source import checked, children, find, identifier, parse, text
from proof_sources import sources


@lru_cache(None)
def circuit(header, *defines, owner=None):
    return Circuit(sources.header(header, owner), *defines)


def exact_body(code, signature, statements, *, template=""):
    model = checked(parse(f"{template} {signature} {{ {statements} }}"))
    expected, = find(model, "function_definition")
    name = identifier(expected)

    def definition(fn):
        return_type = shape(checked(fn.child_by_field_name("type")))
        declarator = checked(fn.child_by_field_name("declarator"))
        args = tuple(shape(n) for n in children(declarator) if n != declarator.child_by_field_name("declarator"))
        body = shape(checked(fn.child_by_field_name("body")))
        params = fn.parent.child_by_field_name("parameters") if template else None

        return return_type, args, body, shape(params) if params else None

    target = definition(expected)

    if any(definition(fn) == target for fn in code.by_function[name]):
        return

    raise ArithmeticError(f"Unexpected signature or evaluation order in {name}")


def writes(code, name, values):
    changes = []

    for node in find(code.root, "init_declarator", "assignment_expression", "update_expression"):
        operand = (node.child_by_field_name("declarator") or node.child_by_field_name("left")
                   or node.child_by_field_name("argument"))

        if operand is not None and identifier(operand) == name:
            changes.append(list(projections(checked(node)))[-1][0])

    if changes != [pattern(f"{name} = {value};")[0] for value in values]:
        raise ArithmeticError(f"Unexpected assignments to {name}")


def polynomial():
    power = circuit("pow_impl.hpp")
    nearest = "support::is_constant_evaluated() && support::fenv::configured_rounding_mode == CCM_FE_TONEAREST"
    exact_body(power, "double pow_madd(double x, double y, double z) noexcept",
               f"return Bounded || ({nearest}) ? (x * y) + z : support::multiply_add(x, y, z);")
    exact_body(power, "double pow_quadratic(double x, double c0, double c1, double c2) noexcept",
               f"return {nearest} ? x * (x * c2 + c1) + c0 : support::polyeval(x, c0, c1, c2);")
    exact_body(power, "double pow_quintic(double x, double x2, const double (&coeffs)[First + 6]) noexcept", """
        const double c0 = pow_madd<Bounded>(x, coeffs[First + 1], coeffs[First]);
        const double c1 = pow_madd<Bounded>(x, coeffs[First + 3], coeffs[First + 2]);
        const double c2 = pow_madd<Bounded>(x, coeffs[First + 5], coeffs[First + 4]);
        if constexpr (Bounded) { return c0 + x2 * (c1 + x2 * c2); }
        else { return pow_quadratic(x2, c0, c1, c2); }
    """, template="template <cpp::size_t First = 0, bool Bounded = false>")
    power.require("pow_kernel", [
        """dx_c0 = types::exact_mult(POW_LOG2_COEFFS[0], dx);
           const double dx2 = dx * dx;
           const double p = pow_quintic<1>(dx, dx2, POW_LOG2_COEFFS);""",
        """const double lo6_sqr = lo6 * lo6;
           const double d0 = support::multiply_add(lo6, POW_EXP2_COEFFS[2], POW_EXP2_COEFFS[1]);
           const double d1 = support::multiply_add(lo6, POW_EXP2_COEFFS[4], POW_EXP2_COEFFS[3]);
           const double pp = support::polyeval(lo6_sqr, d0, d1, POW_EXP2_COEFFS[5]);""",
    ], ordered=True)
    circuit("powf_impl.hpp").require("powf_impl", [
        "const double dx2 = dx * dx; const double p = pow_quintic(dx, dx2, powf_log::COEFFS);",
        "const double lo6_sqr = lo6 * lo6; const double pp = pow_quintic(lo6, lo6_sqr, POW_EXP2_COEFFS);",
    ], ordered=True)

    exact_body(power, "types::DoubleDouble compensated_horner(const types::DoubleDouble & x, const types::DoubleDouble (&coeffs)[N]) noexcept", """
        double tail = coeffs[N - 1].hi;
        for (cpp::size_t i = N - 1; i > Tail; --i)
        {
            tail = support::multiply_add(x.hi, tail, coeffs[i - 1].hi);
        }

        types::DoubleDouble p{tail, 0.0};
        for (cpp::size_t i = Tail; i > 0; --i)
        {
            const auto & c = coeffs[i - 1];
            const auto product = types::quick_mult(x, p);
            const auto sum = types::exact_add(c.hi, product.hi);
            p = {sum.hi, sum.lo + (c.lo + product.lo)};
        }

        return p;
    """)
    power.require("pow_double_double", [
        "p = pow_kernel_detail::compensated_horner<4>(dx2, POW_DD_LOG2P_COEFFS);",
        "pp = pow_kernel_detail::compensated_horner<6>(lo6, POW_DD_EXP2_COEFFS);",
    ], ordered=True)

    circuit("powf_impl.hpp").require("powf_double_double", [
        "p = support::polyeval(DoubleDouble{dx2, 0.0}, POW_DD_LOG2P_COEFFS);",
        "pp = support::polyeval(lo6, POW_DD_EXP2_COEFFS);",
    ], ordered=True)


def first_reduction():
    exact_body(circuit("double_double.hpp"), "DoubleDouble exact_add(double a, double b)", """
        DoubleDouble sum{};
        support::fast_two_sum(sum.hi, sum.lo, a, b);
        return sum;
    """)
    exact_body(circuit("math_support.hpp"), "void fast_two_sum(T & hi, T & lo, T a, T b)", """
        hi = fp::narrow_eval(a + b);
        T const e = hi - a;
        lo = b - e;
    """)
    exact_body(circuit("narrow_eval.hpp"), "T narrow_eval(T value) noexcept", """
        if constexpr (has_excess_precision<T>)
        {
            if (!is_constant_evaluated())
            {
                volatile T narrowed = value;
                return narrowed;
            }
        }

        return value;
    """)

    power = circuit("pow_impl.hpp")
    exact_body(power, "bool pow_uses_runtime_fma() noexcept",
               "return rt::use_fused_multiply_add && !support::is_constant_evaluated();")
    power.require("pow_kernel", [
        "base_bits.is_subnormal()", "exponent_adjust = -1074;",
        "x_mantissa = base_bits.uintval() & FPBits_t::fraction_mask;",
        "x_mantissa >> (FPBits_t::fraction_length - 7)",
        "x_mantissa | support::bit_cast<cpp::uint64_t>(1.0)",
        "!support::is_constant_evaluated() || x_mantissa != 0",
        "support::constants::RD[static_cast<cpp::size_t>(idx_x)]",
        "if (pow_uses_runtime_fma())",
        "x_mantissa | (cpp::uint64_t{1} << FPBits_t::fraction_length)",
        "residual = m * static_cast<cpp::int64_t>(r * 0x1p8) - (cpp::int64_t{1} << 60);",
    ], ordered=True)
    writes(power, "dx", ["0.0", "support::multiply_add(r, m_x, -1.0)", "static_cast<double>(residual) * 0x1p-60"])
    writes(power, "one_plus_dx", ["types::exact_add(1.0, dx)"])
    writes(power, "r2_prod", ["quick_mult(r2, one_plus_dx)"])


def fast():
    first_reduction()
    power = circuit("pow_impl.hpp")
    power.require("pow_fast_reconstruct", [
        "z = lo6_hi + y6_log2_x.lo;",
        "z_lo = (lo6_hi - z) + y6_log2_x.lo;",
        "z_abs < 0x1.0p-200 && z_abs != 0.0",
        "w = types::exact_mult(POW_FAST_EXP2_C1.hi, z);",
        "a = pow_madd(z, POW_FAST_EXP2_COEFFS[1], POW_FAST_EXP2_COEFFS[0]);",
        "b = pow_madd(z, POW_FAST_EXP2_COEFFS[3], POW_FAST_EXP2_COEFFS[2]);",
        "c = pow_madd(z2, POW_FAST_EXP2_COEFFS[4], b);",
        "pv = pow_madd(z2, c, a);",
        "s = pow_madd(z2, pv, w.lo);",
        "err = r_hi * eps;",
        "lower = r_hi + (r_lo - err);",
        "upper = r_hi + (r_lo + err);",
        "accepted = lower == upper;",
        "return upper * exp2_hi_val;",
    ], ordered=True)
    power.require("pow_near_one", [
        "scaled = types::exact_mult(y6, u);",
        "eps = pow_madd(second_order, 0x1p-54, 0x1p-63);",
        "pow_fast_reconstruct(types::exact_add(head.hi, low), eps, sign, accepted)",
    ], ordered=True)
    permitted = "(pow_uses_runtime_fma() || support::fenv::rounding_mode_is_round_to_nearest())"
    power.require("pow_kernel", [
        f"is_pow_near_one(base, exp) && {permitted}",
        "dx_c0 = types::exact_mult(POW_LOG2_COEFFS[0], dx);",
        "log2_x_lo = pow_madd(dx2, p, dx_c0.lo + log2_r.mid);",
        "y6_log2_x = types::exact_mult(y6, log2_x.hi);",
        "y6_log2_x.lo = pow_madd(y6, log2_x.lo, y6_log2_x.lo);",
        "eps = pow_madd(y6_abs, POW_FAST_ERR_PER_Y6, POW_FAST_ERR_BASE);",
        f"y6_abs < POW_FAST_Y6_LIMIT && {permitted}",
        "pow_fast_reconstruct(y6_log2_x, eps, sign, accepted)",
        "if constexpr (FastOnly)", "if (dd == 0.0)", "return {};",
    ], ordered=True)


def exp_residual():
    fast()
    circuit("double_double.hpp", "CCMATH_USE_FUSED_MULTIPLY_ADD").require("exact_mult", [
        "r.hi = a * b;", "r.lo = exact_fma(a, b, -r.hi);", "return dekker_mult(a, b);",
    ], ordered=True)
    nearest = circuit("nearest_integer.hpp")
    exact_body(nearest, "double nearest_integer(double x)", """
        double offset = 0x1.8p52;
        if (CCM_UNLIKELY(!(x >= -0x1p51 && x <= 0x1p51)))
        {
            if (!(x < 0x1p52 && x > -0x1p52)) { return x; }
            offset = x < 0.0 ? -0x1.0p52 : 0x1.0p52;
        }
        return nearest_integer_with_offset(x, offset);
    """)

    for defines, guard in (((), ""), (("CCM_MATH_HAS_ASSUME_ROUND_NEAREST_ONLY",), "if constexpr (has_excess_precision<T>)")):
        exact_body(circuit("nearest_integer.hpp", *defines), "T nearest_integer_with_offset(T x, T offset)",
                   "const T r = narrow_eval(x + offset) - offset;" + guard + """
            {
                if (!is_constant_evaluated() && CCM_UNLIKELY(FPBits<T>::abs_value(x - r) >= T{0.5}))
                {
                    if (x > r + T{0.5}) { return r + T{1}; }
                    if (x < r - T{0.5}) { return r - T{1}; }
                }
            }
            return r;
        """)

    absolute = "return bit_cast<T>(bit_cast<storage_type>(x) & BASE::exponent_significand_mask);"
    exact_body(circuit("fp_bits.hpp"), "T abs_value(T x)", absolute)
    exact_body(circuit("fp_bits.hpp", "CCMATH_HAS_SCALAR_SSE2", "CCMATH_COMPILER_MSVC"), "T abs_value(T x)", """
        if constexpr (get_fp_type<T>() == FPType::eBinary64)
        {
            if (!is_constant_evaluated())
            {
                return static_cast<T>(_mm_cvtsd_f64(_mm_andnot_pd(_mm_set_sd(-0.0), _mm_set_sd(static_cast<double>(x)))));
            }
        }
    """ + absolute)

    power = circuit("pow_impl.hpp")
    residual = ["hm = support::fp::nearest_integer(y6_log2_x.hi);", "lo6_hi = y6_log2_x.hi - hm;"]
    power.require("pow_double_double", [
        "y6_log2_x = quick_mult(y6, log2_x);", *residual,
        "lo6 = types::exact_add(lo6_hi, y6_log2_x.lo);",
        "pow_kernel_detail::compensated_horner<6>(lo6, POW_DD_EXP2_COEFFS)",
    ], ordered=True)
    power.require("pow_kernel", [
        "if (!clamped)", "return dd;", *residual, "lo6 = lo6_hi + y6_log2_x.lo;",
    ], ordered=True)


def accurate(margin):
    exp_residual()
    circuit("double_double.hpp").require("quick_mult", [
        "exact_mult(a.hi, b.hi)", "exact_fma(a.hi, b.lo, r.lo)", "exact_fma(a.lo, b.hi, t1)", "r.lo = t2;",
    ], ordered=True)

    power = circuit("pow_impl.hpp")
    power.require("second_index", [
        "return static_cast<cpp::size_t>(support::fp::nearest_integer(support::multiply_add(dx, 0x1.0p14, 0x1.0p6)));",
    ])
    power.require("log2_correction", [
        "const types::DoubleDouble log2_x_mid{lr.mid, lr.lo};",
        "lr2 = LOG2_R2_DD[idx2];",
        "const types::DoubleDouble log2_r2_dd{lr2.lo, lr2.hi};",
        "return ordered_add(types::add(log2_r2_dd, log2_x_mid), log2_1p);",
    ], ordered=True)
    power.require("pow_double_double", [
        "idx2 = pow_kernel_detail::second_index(dx);",
        "r2 = support::constants::R2[idx2];",
        "dx2_hi = r2_prod.hi - 1.0;",
        "dx2 = types::exact_add(dx2_hi, r2_prod.lo);",
        "pow_kernel_detail::compensated_horner<4>(dx2, POW_DD_LOG2P_COEFFS)",
        "log2_1p = quick_mult(dx2, p);",
        "log2_x_low = pow_kernel_detail::log2_correction(lr, idx2, log2_1p);",
        "hi_dd = types::exact_add(e_x, lr.hi);",
        "log2_x = pow_kernel_detail::ordered_add(hi_dd, log2_x_low);",
        "rr = quick_mult(exp2_hm, pp);",
        "pow_kernel_detail::round_pair({rr.hi, rr.lo - error}) != pow_kernel_detail::round_pair({rr.hi, rr.lo + error})",
        "collapsed = pow_kernel_detail::round_pair(rr);",
        "result = collapsed * scale;",
        "pow_int_detail::round_subnormal_units(rr.hi * scale_to_units, rr.lo * scale_to_units, neg, support::fenv::get_rounding_mode())",
    ], ordered=True)
    power.require("round_subnormal_units", [
        "units = static_cast<cpp::int64_t>(hi + lo);",
        "magnitude = support::bit_cast<double>(static_cast<cpp::uint64_t>(units));",
        "return neg ? -magnitude : magnitude;",
    ], ordered=True)
    power.require("pow_kernel", [
        "if (!clamped)", "small_fraction && scale != 1.0 && dd == 0.0", "if (dd == 0.0)",
        "dd = pow_double_double(idx_x, dx, m_x, static_cast<double>(e_x), y6, sign, scale, !small_fraction);",
    ], ordered=True)

    exact_body(circuit("dyadic_float.hpp"), "DyadicFloat<Bits> approx_reciprocal(const DyadicFloat<Bits> & a)", """
        DyadicFloat<Bits> x(Sign::POS, -32 - a.exponent - static_cast<int>(Bits),
            static_cast<cpp::uint64_t>(0xFFFFFFFFFFFFFFFFULL) / static_cast<cpp::uint64_t>(a.mantissa >> (Bits - StartBits)));
        const DyadicFloat<Bits> two(Sign::POS, 1, 1);
        cpp::size_t ok_bits = StartBits - 1;
        while (ok_bits < Bits)
        {
            x = quick_mul(x, quick_sub(two, quick_mul(a, x)));
            ok_bits = (2 * ok_bits) - 1;
        }
        return x;
    """, template="template <cpp::size_t Bits, cpp::size_t StartBits = 32>")

    power.require("pow_wide_value", [
        "using Wide = types::DyadicFloat<256>;",
        "if (mantissa >= 1.5)", "mantissa *= 0.5;", "++exponent;",
        "offset = multiply_add(Wide{static_cast<double>(exponent)}, Wide{y}, Wide{-static_cast<double>(scale)});",
        "quick_mul(offset, ln2)",
        "quick_mul(Wide{mantissa - 1.0}, approx_reciprocal(quick_add(Wide{mantissa}, Wide{1.0})))",
        "square = quick_mul(z, z);",
        "for (unsigned k = 3; k <= 113; k += 2)",
        "term = quick_mul(term, square);",
        "if (term.exponent < z.exponent - 256)",
        "quotient.mantissa.div_uint_half_times_pow_2(k, 0);",
        "sum = quick_add(sum, quotient.normalize());",
        "remainder = multiply_add(Wide{2.0 * y}, sum, remainder);",
        "remainder.get_unbiased_exponent() < -32",
        "squarings = tiny ? 0 : 16;",
        "mul_pow_2(remainder, -squarings)",
        "Wide power{1.0};",
        "for (unsigned k = tiny ? 7U : 16U; k > 0; --k)",
        "power = quick_mul(power, reduced);",
        "power.mantissa.div_uint_half_times_pow_2(k, 0);",
        "power = quick_add(Wide{1.0}, power.normalize());",
        "for (int i = 0; i < squarings; ++i)", "power = quick_mul(power, power);",
        "power.exponent += scale;",
    ], ordered=True)
    circuit("pow_impl.hpp", "CCM_CONFIG_EXIT_ON_ROUNDING_FAILURE").require("pow_wide", [
        "if (final_rounding)",
        f"constexpr int error_log2_ulps = {margin};",
        "const types::DyadicFloat<256> error{types::Sign::POS, power.exponent + error_log2_ulps, types::UInt<256>{1}};",
        "const Bits lower(quick_sub(power, error).generic_as<T, false>());",
        "const Bits upper(quick_add(power, error).generic_as<T, false>());",
        "lower.uintval() != upper.uintval()",
    ], ordered=True)


def exact_fma():
    code = circuit("double_double.hpp", "CCMATH_HAS_SCALAR_SSE2")
    exact_body(circuit("double_double.hpp", "__FMA__"), "double dekker_product(double a, double b)", """
        if (!support::is_constant_evaluated()) { return support::fp::rounding_barrier(a * b); }
        return a * b;
    """)
    code.require("exact_fma", [
        "constexpr unsigned check = _MM_EXCEPT_INEXACT | _MM_MASK_INEXACT;",
        "if ((_mm_getcsr() & (check | _MM_ROUND_MASK)) == check)",
        "const int ex = exact_fma_ct_exponent(x);",
        "const int ey = exact_fma_ct_exponent(y);",
        "const int ez = exact_fma_ct_exponent(z);",
        "if (exact_fma_ct_product_in_range(ex, ey) && exact_fma_ct_addend_in_range(ez)) { return fma_round_to_odd(x, y, z); }",
    ], ordered=True)
    code.require("split", [
        "t1 = dekker_product(C, a);", "t2 = a - t1;", "hi = t1 + t2;", "return {hi, a - hi};",
    ], ordered=True)
    code.require("dekker_mult", [
        "split(a)", "split(b)", "hi = dekker_product(a, b);", "(as.hi * bs.hi) - hi",
        "(as.hi * bs.lo) + t1", "(as.lo * bs.hi) + t2", "(as.lo * bs.lo) + t3",
    ], ordered=True)
    exact_body(code, "DoubleDouble two_sum(double a, double b)", """
        DoubleDouble sum{};
        support::two_sum(sum.hi, sum.lo, a, b);
        return sum;
    """)
    exact_body(circuit("math_support.hpp"), "void two_sum(T & s, T & t, T a, T b)", """
        s = fp::narrow_eval(a + b);
        T const a_prime = fp::narrow_eval(s - b);
        T const b_prime = s - a_prime;
        T const delta_a = a - a_prime;
        T const delta_b = b - b_prime;
        t = delta_a + delta_b;
    """)
    code.require("fma_round_to_odd", [
        "dekker_mult(x, y)", "two_sum(z, u.hi)", "add_round_to_odd(t.lo, u.lo)", "return t.hi + v;",
    ], ordered=True)
    exact_body(code, "bool exact_fma_ct_product_in_range(int ex, int ey)", """
        return ex >= EXACT_FMA_CT_MIN_OPERAND_EXPONENT && ex <= EXACT_FMA_CT_MAX_EXPONENT
            && ey >= EXACT_FMA_CT_MIN_OPERAND_EXPONENT && ey <= EXACT_FMA_CT_MAX_EXPONENT
            && ex + ey >= EXACT_FMA_CT_MIN_TERM_EXPONENT && ex + ey <= EXACT_FMA_CT_MAX_EXPONENT;
    """)
    exact_body(code, "bool exact_fma_ct_addend_in_range(int ez)",
               "return ez >= EXACT_FMA_CT_MIN_TERM_EXPONENT && ez <= EXACT_FMA_CT_MAX_EXPONENT;")
    code.require("exact_fma_ct_route", [
        "if (!exact_fma_ct_product_in_range(ex, ey)) { return ExactFmaCtRoute::software; }",
        "exact_fma_ct_addend_in_range(ez) ? ExactFmaCtRoute::in_range : ExactFmaCtRoute::software",
    ], ordered=True)
    code.require("exact_fma_ct_apply", [
        "case ExactFmaCtRoute::in_range: result = fma_round_to_odd(x, y, z); return result != 0.0;",
    ])

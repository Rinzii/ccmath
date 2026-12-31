# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

from cpp_circuit import pattern, replace_nodes, shape
from cpp_source import checked, find, identifier, parse, text, value
from power_circuits import circuit, exact_body


def member(root, model, kind, name=None):
    expected, = find(checked(parse(model)), kind)
    matches = []

    for node in find(root, kind):
        if name and identifier(node.parent) != name:
            continue

        if shape(checked(node)) == shape(expected):
            matches.append(node)

    if len(matches) != 1:
        raise ArithmeticError(f"Expected one {kind} matching {model}")

    return matches[0]


def representation(bits, negative):
    declarations = [
        ("alias_declaration", None,
         "using FPRepSem = cpp::conditional_t<fp_type == FPType::eBinary80, FPStorage80, FPStorage<fp_type>>;",
         "using FPRepSem = cpp::conditional_t<fp_type == FPType::eBinary80, FPStorage<fp_type>, FPStorage80>;"),
        ("base_class_clause", "FPRepImpl", "struct FPRepImpl : FPRepSem<fp_type> {};", ": FPStorage80"),
    ]

    for owner, arg, base in (("FPBits", "T", "bit_cast<storage_type>(x)"),
                             ("FPBits", "storage_type", "x"), ("FPRepImpl", "storage_type", "x")):
        signature = f"constexpr explicit {owner}({arg} x)"
        model = f"struct {owner} {{ {signature} : BASE({base}) {{}} }};"
        declarations.append(("function_definition", None, model, signature + " : BASE(0) {}"))

    for kind, owner, model, wrong in declarations:
        node = member(bits.root, model, kind, owner)

        if negative:
            edited = replace_nodes(bits.root, [node], wrong)

            try:
                member(edited, model, kind, owner)
            except ArithmeticError:
                continue

            raise ArithmeticError(f"Accepted {wrong}")


def floating_point(negative):
    bits = circuit("fp_bits.hpp")
    representation(bits, negative)
    bits.require(None, ["quiet_bit_mask = static_cast<storage_type>(1) << (fraction_length - 1);"])
    operations = {
        "encode": "sign.is_neg() ? sign_mask | magnitude : magnitude",
        "sign": "return (bits & sign_mask) ? types::Sign::NEG : types::Sign::POS;",
        "is_nan": "return (bits & exponent_significand_mask) > exponent_mask;",
        "is_finite": "return (bits & exponent_mask) != exponent_mask;",
        "uintval": "return bits & fp_bits_mask;",
        "one": "encode(sign, BASE::one_bits)",
        "inf": "encode(sign, BASE::inf_bits)",
        "abs": "return RetT(bits & BASE::exponent_significand_mask);",
        "is_signaling_nan": "return is_nan() && !is_quiet_nan();",
        "is_neg": "return static_cast<bool>(bits & sign_mask);",
        "get_val": "return bit_cast<T>(BASE::bits);",
        "get_biased_exponent": "return static_cast<cpp::uint16_t>((bits & exponent_mask) >> significand_length);",
        "get_exponent": "return static_cast<int>(get_biased_exponent()) - exponent_bias;",
    }

    for name, operation in operations.items():
        bits.require(name, [operation])

    sign = circuit("sign.hpp", owner="types")
    sign.require("is_neg", ["return m_is_negative_val;"])
    sign.require("Sign", ["m_is_negative_val(is_negative)"])
    sign.require(None, ["Sign::NEG = Sign(true);", "Sign::POS = Sign(false);"], ordered=True)

    if negative:
        bits.reject("(bits & exponent_significand_mask) > exponent_mask", "(bits & exponent_significand_mask) >= exponent_mask")
        bits.reject("is_nan() && !is_quiet_nan()", "is_nan() && is_quiet_nan()")
        bits.reject("fraction_length - 1", "fraction_length - 2")
        bits.reject("sign_mask | magnitude", "magnitude")
        bits.reject(operations["one"], "encode(sign, 0)")
        bits.reject(operations["inf"], "encode(sign, BASE::max_normal_bits)")


def trailing_zeros(negative):
    portable = circuit("bits.hpp")
    portable.require(None, [
        "value_bits = cpp::numeric_limits<T>::digits != 0 ? cpp::numeric_limits<T>::digits : static_cast<int>(sizeof(T) * CHAR_BIT);",
    ])
    prefix = ["digits = value_bits<T>;", "if (value == 0) { return digits; }"]
    portable.require("countr_zero", [*prefix, "value >>= shift;", "zero_bits |= shift;"], ordered=True)
    msvc = circuit("bits.hpp", "CCMATH_COMPILER_MSVC", "CCM_TARGET_ARCH_X86_64")
    scan = "_BitScanForward64(&index, static_cast<unsigned long long>(value))"
    msvc.require("countr_zero", [
        *prefix, "if constexpr (digits <= 64)", "if (!is_constant_evaluated())", scan, "return static_cast<int>(index);",
    ], ordered=True)
    builtin = circuit("bits.hpp", "CCM_BUILTIN___builtin_ctz=1", "CCM_BUILTIN___builtin_ctzll=1", "CCM_BUILTIN___builtin_ctzg=1")
    wide = "__builtin_ctzll(static_cast<unsigned long long>(value))"
    builtin.require("countr_zero", [
        *prefix, "digits <= cpp::numeric_limits<unsigned>::digits", "__builtin_ctz(static_cast<unsigned>(value))",
        "digits <= cpp::numeric_limits<unsigned long long>::digits", wide, "__builtin_ctzg(value, digits)",
    ], ordered=True)

    if negative:
        portable.reject("digits = value_bits<T>;", "digits = 32")
        msvc.reject(scan, "_BitScanReverse64(&index, static_cast<unsigned long long>(value))")
        builtin.reject(wide, "__builtin_ctz(static_cast<unsigned>(value))")


def exponent_cutoff(power):
    left, = pattern("exp_bits.abs().get_val()")
    cutoffs = []

    for fn in power.by_function["pow_impl"]:
        for guard in find(fn, "if_statement"):
            condition = guard.child_by_field_name("condition").child_by_field_name("value")

            if condition and condition.type == "binary_expression" and shape(condition)[:3] == ("binary_expression", left, ">="):
                limit = condition.child_by_field_name("right")

                if limit.type != "number_literal":
                    raise ArithmeticError("Expected a literal upper bound on |exp|")

                value(text(limit))
                cutoffs.append(text(limit))

    cutoff, = cutoffs

    return cutoff


def special_cases(negative=False):
    public = circuit("pow.hpp")
    exact_body(public, "T pow(T base, T exp)", "return _internal::gen::pow_gen(base, exp);")
    public.require("pow", ["return _internal::gen::pow_gen(base, exp);"])
    circuit("kernel.hpp", owner="__pow").require("pow_gen", [
        "if constexpr (cpp::is_same_v<T, double>) { return impl::pow_impl(base, exp); }",
    ])
    power = circuit("pow_impl.hpp")
    power.require("pow_impl", ["return internal::impl::pow_impl(base, exp);"])
    exact_body(power, "int fraction_bits(support::fp::FPBits<T> bits) noexcept", """
        using Bits = support::fp::FPBits<T>;
        const int zeros = support::countr_zero(bits.uintval() | Bits::exponent_mask);
        return static_cast<int>(Bits::fraction_length) - bits.get_exponent() - zeros;
    """)
    offset = "pow_kernel_detail::fraction_bits(support::fp::FPBits<T>{val})"
    power.require("is_odd_integer", [f"return {offset} == 0;"])
    power.require("is_integer", [f"return {offset} <= 0;"])
    power.require("negative_power_of_zero", [
        "if (exponent.is_finite()) { support::fenv::report_error(ERANGE, CCM_FE_DIVBYZERO); }",
        "support::fp::FPBits<T>::inf(negative ? types::Sign::NEG : types::Sign::POS)",
    ], ordered=True)
    power.require("pow_impl", [
        "base < 0.0 && !is_integer(exp)", "if (is_odd_integer(exp))", "sign = FPBits_t::sign_mask;",
        "base = base_bits.abs().get_val();",
    ], ordered=True)

    if negative:
        public.reject("_internal::gen::pow_gen(base, exp)", "_internal::gen::pow_gen(exp, base)")
        public.reject("return _internal::gen::pow_gen(base, exp);", "return base;")
        power.reject(f"{offset} <= 0", f"{offset} < 0")
        power.reject("exponent.is_finite()", "true")
        power.reject("sign = FPBits_t::sign_mask;", "sign = 0")

    floating_point(negative)
    trailing_zeros(negative)

    return exponent_cutoff(power)

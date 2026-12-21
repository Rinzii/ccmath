# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
set(include_dir "${headers}/ccmath")
include("${CMAKE_CURRENT_LIST_DIR}/../source.cmake")
read_header(public math/power/pow.hpp)
read_header(policy "${pow_dir}/policy.hpp")
read_header(kernel "${pow_dir}/kernel.hpp")
read_header(impl "${pow_dir}/pow_impl.hpp")
read_header(fp __internal/support/fp/fp_bits.hpp)
read_header(bits __internal/support/bits.hpp)
read_header(sign __internal/types/sign.hpp)

check_operations(public "pow dispatch"
    "if (!_internal::support::is_constant_evaluated())"
    "return _internal::rt::pow_rt(base, exp);"
    "reference = _internal::gen::pow_gen(base, exp);")
check_operations(policy "pow_rt"
    "builtin::has_runtime_pow<T>"
    "!support::fenv::rounding_mode_is_round_to_nearest() || pow_needs_generic_kernel(base, exp)"
    "return gen::pow_gen<T>(base, exp);"
    "return builtin::pow_rt(base, exp);"
    "return gen::pow_gen<T>(base, exp);")
check_operations(kernel "pow_gen" "std::is_same_v<T, double>" "return impl::pow_impl(base, exp);")
check_operations(impl "pow_impl" "return internal::impl::pow_impl(base, exp);")

check_operations(impl is_odd_integer "is_odd_integer(double val)" "return (x_e + lsb == unit_exponent);")
check_operations(impl is_integer "is_integer(double val)" "return (x_e + lsb >= unit_exponent);")
check_operations(impl negative_power_of_zero
    "if (exponent.is_finite())"
    "set_errno_if_required(ERANGE)" "raise_except_if_required(CCM_FE_DIVBYZERO)"
    "inf(negative ? types::Sign::NEG : types::Sign::POS)")
# Stop at sign selection; changes to the subsequent arithmetic must not invalidate this proof.
check_operations(impl "negative base"
    "base < 0.0 && !is_integer(exp)"
    "if (is_odd_integer(exp))" "sign = FPBits_t::sign_mask;"
    "base = base_bits.abs().get_val();")

check_operations(bits countr_zero
        "value_bits = std::numeric_limits<T>::digits != 0 ? std::numeric_limits<T>::digits : static_cast<int>(sizeof(T) * CHAR_BIT);"
        "countr_zero(T value)" "digits = value_bits<T>;"
        "if (value == 0)" "return digits;"
        "digits <= 64" "if (!is_constant_evaluated())"
        "_BitScanForward64(&index, static_cast<unsigned long long>(value));" "return static_cast<int>(index);"
        "digits <= std::numeric_limits<unsigned>::digits" "__builtin_ctz(static_cast<unsigned>(value))"
        "digits <= std::numeric_limits<unsigned long long>::digits" "__builtin_ctzll(static_cast<unsigned long long>(value))"
        "__builtin_ctzg(value, digits)" "value >>= shift;" "zero_bits |= shift;")
check_operations(fp quiet_bit_mask "quiet_bit_mask = static_cast<storage_type>(1) << (fraction_length - 1);")
check_operations(fp encode "sign.is_neg() ? sign_mask | magnitude : magnitude")
check_operations(fp sign "return (bits & sign_mask) ? types::Sign::NEG : types::Sign::POS;")
check_operations(fp is_nan "return (bits & exponent_significand_mask) > exponent_mask;")
check_operations(fp is_finite "return (bits & exponent_mask) != exponent_mask;")
check_operations(fp FPRepSem "fp_type == FPType::eBinary80, FPStorage80, FPStorage<fp_type>>;")
check_operations(fp FPRepImpl "struct FPRepImpl : FPRepSem<fp_type>" "FPRepImpl(storage_type x) : BASE(x)")
check_operations(fp uintval "return bits & fp_bits_mask;")
check_operations(fp one "encode(sign, BASE::one_bits)")
check_operations(fp inf "encode(sign, BASE::inf_bits)")
check_operations(fp abs "return RetT(bits & BASE::exponent_significand_mask);")
check_operations(fp is_signaling_nan "return is_nan() && !is_quiet_nan();")
check_operations(fp is_neg "return static_cast<bool>(bits & sign_mask);")
check_operations(fp FPBits "FPBits(T x) : BASE(bit_cast<storage_type>(x))" "FPBits(storage_type x) : BASE(x)")
check_operations(fp get_val "return bit_cast<T>(BASE::bits);")
check_operations(sign "sign encoding" "return m_is_negative_val;" "m_is_negative_val(is_negative)"
    "Sign::NEG = Sign(true);" "Sign::POS = Sign(false);")

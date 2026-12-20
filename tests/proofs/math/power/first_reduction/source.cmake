# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
set(include_dir "${root}/include/ccmath")
include("${CMAKE_CURRENT_LIST_DIR}/../source.cmake")
read_header(pow "${pow_dir}/pow_impl.hpp")
read_header(dd __internal/types/double_double.hpp)
read_header(common __internal/support/common_math_constants.hpp)
read_header(support __internal/support/math_support.hpp)
read_header(narrow __internal/support/fp/narrow_eval.hpp)

check_operations(dd exact_add CONSECUTIVE
    "exact_add(double a, double b) { DoubleDouble sum{};"
    "support::fast_two_sum(sum.hi, sum.lo, a, b);"
    "return sum; }")

check_operations(support fast_two_sum CONSECUTIVE
    "fast_two_sum(T & hi, T & lo, T a, T b) {"
    "hi = fp::narrow_eval(a + b);"
    "T const e = hi - a;"
    "lo = b - e; }")

check_operations(narrow narrow_eval CONSECUTIVE
    "narrow_eval(T value) noexcept { if constexpr (has_excess_precision<T>) {"
    "if (!is_constant_evaluated()) { volatile T narrowed = value;"
    "return narrowed; } } return value; }")

check_operations(pow pow_uses_runtime_fma
    "pow_uses_runtime_fma() noexcept"
    "return builtin::target_cpu_has_fma && !support::is_constant_evaluated();")

check_operations(pow "mantissa reduction"
    "base_bits.is_subnormal()" "exponent_adjust = -1074;"
    "x_mantissa = base_bits.uintval() & FPBits_t::fraction_mask;"
    "x_mantissa >> (FPBits_t::fraction_length - 7)"
    "x_mantissa | support::bit_cast<std::uint64_t>(1.0)"
    "!support::is_constant_evaluated() || x_mantissa != 0"
        "RD[static_cast<std::size_t>(idx_x)]"
    "if (pow_uses_runtime_fma())"
    "x_mantissa | (std::uint64_t{1} << FPBits_t::fraction_length)"
    "residual = m * static_cast<std::int64_t>(r * 0x1p8) - (std::int64_t{1} << 60);")

check_assignments(pow dx
    "0.0"
    "support::multiply_add(r, m_x, -1.0)"
    "static_cast<double>(residual) * 0x1p-60")
check_assignments(pow one_plus_dx "types::exact_add(1.0, dx)")
check_assignments(pow r2_prod "quick_mult(r2, one_plus_dx)")

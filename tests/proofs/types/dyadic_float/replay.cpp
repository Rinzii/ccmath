/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */
#include "ccmath/__internal/types/dyadic_float.hpp"

#include <cfloat>
#include <cstdint>
#include <cstdio>
#include <limits>

namespace
{
	using ccm::_internal::types::DyadicFloat;
	using ccm::_internal::types::Sign;
	using D	   = DyadicFloat<128>;
	using Word = std::uint64_t;
	using FP   = ccm::_internal::support::fp::FPBits<double>;

	static_assert(std::numeric_limits<int>::min() == -2147483647 - 1 && std::numeric_limits<int>::max() == 2147483647);
	static_assert(std::numeric_limits<unsigned>::digits == 32);
	static_assert(FP::fraction_length == 52 && FP::exponent_bias == 1023 && FP::max_biased_exponent == 2047 && sizeof(double) == sizeof(Word));

	constexpr bool normalize_and_shift()
	{
		using Small = DyadicFloat<64>;
		Small x(Sign::NEG, 5, 3);
		if (x.sign != Sign::NEG || x.exponent != -57 || x.mantissa != Small::mantissa_type(0xc000000000000000ULL))
		{
			return false;
		}

		x.shift_right(62);
		if (x.exponent != 5 || x.mantissa != 3)
		{
			return false;
		}

		x.shift_right(1);
		if (x.exponent != 6 || x.mantissa != 1)
		{
			return false;
		}

		x.shift_left(63);
		x.shift_left(1);
		if (x.exponent != -58 || !x.mantissa.is_zero())
		{
			return false;
		}

		x.normalize();
		if (x.exponent != -58 || x.sign != Sign::NEG)
		{
			return false;
		}

		x.shift_left(64);
		Small y(Sign::NEG, 0, 1);
		y.shift_right(65);
		return x.exponent == 0 && x.mantissa.is_zero() && x.sign == Sign::NEG && y.exponent == 0 && y.mantissa.is_zero() && y.sign == Sign::NEG;
	}

	static_assert(normalize_and_shift());

	constexpr bool integer_truncation()
	{
		using Small = DyadicFloat<64>;
		Small x;
		if (x.sign != Sign::POS || x.exponent != 0 || !x.mantissa.is_zero())
		{
			return false;
		}

		// Truncate -7/2 to -3 modulo 2^64.
		x.sign	   = Sign::NEG;
		x.exponent = -1;
		x.mantissa = 7;
		if (x.as_mantissa_type() != Small::mantissa_type(0xfffffffffffffffdULL))
		{
			return false;
		}

		// Shifting left twice discards the top two bits, leaving 3 * 4.
		x.sign	   = Sign::POS;
		x.exponent = 2;
		x.mantissa = Small::mantissa_type(0xc000000000000003ULL);
		return x.as_mantissa_type() == 12;
	}

	static_assert(integer_truncation());
	static_assert(D(Sign::POS, -1, 1).as_mantissa_type() == 0);
	static_assert(D(Sign::NEG, -2, 1).as_mantissa_type() == 0);
	static_assert(D(Sign::POS, 128, D::mantissa_type(1) << 127).as_mantissa_type() == 0);
	static_assert(D(Sign::NEG, 129, D::mantissa_type(1) << 127).as_mantissa_type_rounded() == 0);

	// Compare the entire 128-bit mantissa, not just the returned double.
	bool check(const D & x, bool negative, int exponent, Word high, Word low)
	{
		const auto expected = (D::mantissa_type(high) << 64) | D::mantissa_type(low);
		if (x.sign.is_neg() != negative || x.exponent != exponent || x.mantissa != expected)
		{
			std::fputs("DyadicFloat: unexpected sign, exponent or mantissa\n", stderr);
			return false;
		}

		return true;
	}

	bool check_import(Word bits, bool negative, int exponent, Word high, Word low)
	{
		return check(D(FP(bits).get_val()), negative, exponent, high, low);
	}
} // namespace

int main()
{
	if (!check(D(-std::numeric_limits<float>::denorm_min()), true, -276, 0x8000000000000000ULL, 0))
	{
		return 1;
	}
#if LDBL_MANT_DIG == 64 || LDBL_MANT_DIG == 113
	constexpr int fraction = LDBL_MANT_DIG - 1;
	if (!check(D(-0.0L), true, -fraction, 0, 0) || !check(D(-1.5L), true, -127, 0xc000000000000000ULL, 0) ||
		!check(D(std::numeric_limits<long double>::denorm_min()), false, 1 - 16383 - fraction - 127, 0x8000000000000000ULL, 0))
	{
		return 1;
	}
#endif

	return check_import(0, false, -52, 0, 0) && check_import(0x8000000000000000ULL, true, -52, 0, 0) &&
				   check_import(0x8000000000000001ULL, true, -1201, 0x8000000000000000ULL, 0) &&
				   check_import(0x0010000000000000ULL, false, -1149, 0x8000000000000000ULL, 0) &&
				   check_import(0xbff8000000000000ULL, true, -127, 0xc000000000000000ULL, 0) &&
				   check_import(0x7fefffffffffffffULL, false, 896, 0xfffffffffffff800ULL, 0)
			   ? 0
			   : 1;
}

/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "ccmath/math/power/__pow/kernel.hpp"

#include <cfenv>
#include <cinttypes>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <limits>

namespace
{
	using Word			= std::uint64_t;
	using Bits			= ccm::_internal::support::fp::FPBits<double>;
	constexpr Word one	= 0x3ff0000000000000ULL;
	constexpr Word inf	= 0x7ff0000000000000ULL;
	constexpr Word sign = 0x8000000000000000ULL;
	static_assert(sizeof(double) == sizeof(Word) && std::numeric_limits<double>::is_iec559 && std::numeric_limits<double>::digits == 53);
	static_assert(Bits::one().uintval() == one && Bits::inf().uintval() == inf && Bits::sign_mask == sign);
	static_assert(Bits::inf(ccm::_internal::types::Sign::NEG).uintval() == (sign | inf));
	static_assert(Bits::exponent_mask == inf && Bits::exponent_bias == 1023 && Bits::fraction_length == 52);
	static_assert(Bits(~Word{0}).uintval() == ~Word{0} && Bits::exponent_significand_mask == ~sign);
	using ccm::_internal::gen::impl::internal::impl::is_integer;
	using ccm::_internal::gen::impl::internal::impl::is_odd_integer;
	static_assert(!is_odd_integer(std::numeric_limits<double>::infinity()) && !is_odd_integer(-std::numeric_limits<double>::infinity()));

	Word evaluate(Word x, Word y)
	{
		double base, exp;
		std::memcpy(&base, &x, sizeof(x));
		std::memcpy(&exp, &y, sizeof(y));

		const volatile double base_arg = base, exp_arg = exp;
		const double result = ccm::_internal::gen::pow_gen(static_cast<double>(base_arg), static_cast<double>(exp_arg));

		Word bits;
		std::memcpy(&bits, &result, sizeof(bits));
		return bits;
	}

	bool check(Word x, Word y, Word expected)
	{
		const Word bits = evaluate(x, y);
		if (bits != expected)
		{
			std::fprintf(stderr, "pow_gen(%016" PRIx64 ", %016" PRIx64 "): got %016" PRIx64 ", expected %016" PRIx64 "\n", x, y, bits, expected);
		}

		return bits == expected;
	}

	bool check_nan(Word x, Word y)
	{
		const Word bits		 = evaluate(x, y);
		constexpr Word quiet = Word{1} << 51;
		if ((bits & (inf | quiet)) != (inf | quiet))
		{
			std::fprintf(stderr, "pow_gen(%016" PRIx64 ", %016" PRIx64 "): expected a quiet NaN, got %016" PRIx64 "\n", x, y, bits);
			return false;
		}

		return true;
	}

	// modf and fmod classify the decoded value, independently of the header's masked trailing-zero count.
	bool finite_exponent(Word y)
	{
		double exp, integral;
		std::memcpy(&exp, &y, sizeof(exp));
		const bool integer = std::modf(exp, &integral) == 0.0;
		const bool odd	   = integer && std::fmod(std::fabs(exp), 2.0) == 1.0;
		if (is_integer(exp) != integer || is_odd_integer(exp) != odd)
		{
			std::fprintf(stderr, "parity decoder mismatch for %016" PRIx64 "\n", y);
			return false;
		}

		for (Word base_sign : {Word{0}, sign})
		{
			const Word result_sign = odd ? base_sign : 0;
			if (!check(base_sign, y, result_sign | (exp < 0 ? inf : 0)) || !check(base_sign | inf, y, result_sign | (exp < 0 ? 0 : inf)))
			{
				return false;
			}
		}

		if (!integer && (!check_nan(sign | 1, y) || !check_nan(sign | one, y) || !check_nan(sign | (inf - 1), y)))
		{
			return false;
		}

		return true;
	}
} // namespace

int main()
{
	for (int mode : {FE_TONEAREST, FE_DOWNWARD, FE_UPWARD, FE_TOWARDZERO})
	{
		if (std::fesetround(mode) != 0 || std::fegetround() != mode)
		{
			return 1;
		}

		for (Word s : {Word{0}, sign})
		{
			for (Word mag :
				 {Word{0}, Word{1}, Word{0x000fffffffffffff}, Word{0x0010000000000000}, one - 1, one, one + 1, inf - 1, inf, inf + 1, inf | (Word{1} << 51)})
			{
				const Word x = s | mag;
				if (!check(x, 0, one) || !check(x, sign, one) || !check(one, x, one))
				{
					return 1;
				}

				if (mag > 0 && mag < inf && !finite_exponent(x))
				{
					return 1;
				}

				if (mag > inf && (!check_nan(x, one) || !check_nan(sign | one, x)))
				{
					return 1;
				}

				if (mag <= inf)
				{
					double magnitude;
					std::memcpy(&magnitude, &mag, sizeof(mag));
					const Word at_pos_inf = magnitude < 1.0 ? 0 : magnitude == 1.0 ? one : inf;
					const Word at_neg_inf = magnitude < 1.0 ? inf : magnitude == 1.0 ? one : 0;
					if (!check(x, inf, at_pos_inf) || !check(x, sign | inf, at_neg_inf))
					{
						return 1;
					}
				}
			}

			// Each possible position of the lowest significand bit, on either side of the unit exponent.
			for (unsigned lsb = 0; lsb <= 52; ++lsb)
			{
				for (Word field : {Word{1074} - lsb, Word{1075} - lsb, Word{1076} - lsb})
				{
					const Word fraction = lsb == 52 ? 0 : Word{1} << lsb;
					if (!finite_exponent(s | (field << 52) | fraction))
					{
						return 1;
					}
				}
			}
		}
	}

	return 0;
}

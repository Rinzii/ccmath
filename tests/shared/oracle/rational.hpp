#pragma once

#include <gmpxx.h>

#include <algorithm>
#include <cfenv>
#include <cmath>
#include <limits>

namespace ccm::test::oracle
{
	template <typename T>
	mpq_class exact_magnitude(T x)
	{
		int exponent		  = 0;
		T fraction			  = std::frexp(std::abs(x), &exponent);
		mpz_class significand = 0;

		while (fraction != 0)
		{
			fraction		 = std::ldexp(fraction, 16);
			const auto digit = static_cast<unsigned long>(fraction);
			significand		 = (significand << 16) + digit;
			fraction -= static_cast<T>(digit);
			exponent -= 16;
		}

		mpq_class value{significand};
		if (exponent < 0)
		{
			return value >> -exponent;
		}

		return value << exponent;
	}

	inline int binary_exponent(const mpq_class & x)
	{
		const int exponent	   = static_cast<int>(mpz_sizeinbase(x.get_num_mpz_t(), 2)) - static_cast<int>(mpz_sizeinbase(x.get_den_mpz_t(), 2));
		const mpq_class scaled = exponent < 0 ? mpq_class{x << -exponent} : mpq_class{x >> exponent};
		return scaled < 1 ? exponent - 1 : exponent;
	}

	template <typename T>
	T round_rational(const mpq_class & x, int mode)
	{
		if (x == 0)
		{
			return T{};
		}

		using Limits		= std::numeric_limits<T>;
		const bool negative = x < 0;
		const bool away		= mode == (negative ? FE_DOWNWARD : FE_UPWARD);
		mpq_class magnitude = abs(x);
		const int exponent	= binary_exponent(magnitude);
		const int shift		= std::max(exponent + 1, Limits::min_exponent) - Limits::digits;
		if (shift < 0)
		{
			magnitude <<= -shift;
		}
		else
		{
			magnitude >>= shift;
		}

		mpz_class significand, remainder;
		mpz_fdiv_qr(significand.get_mpz_t(), remainder.get_mpz_t(), magnitude.get_num_mpz_t(), magnitude.get_den_mpz_t());
		const int midpoint = cmp(2 * remainder, magnitude.get_den());
		if ((away && remainder != 0) || (mode == FE_TONEAREST && (midpoint > 0 || (midpoint == 0 && mpz_odd_p(significand.get_mpz_t())))))
		{
			++significand;
		}

		if (exponent >= Limits::max_exponent || (shift == Limits::max_exponent - Limits::digits && mpz_tstbit(significand.get_mpz_t(), Limits::digits)))
		{
			const T overflow = away || mode == FE_TONEAREST ? Limits::infinity() : Limits::max();
			return negative ? -overflow : overflow;
		}

		T rounded{};

		for (int bit = Limits::digits; bit >= 0; --bit)
		{
			rounded = 2 * rounded + static_cast<T>(mpz_tstbit(significand.get_mpz_t(), bit));
		}

		rounded = std::ldexp(rounded, shift);
		return negative ? -rounded : rounded;
	}
} // namespace ccm::test::oracle

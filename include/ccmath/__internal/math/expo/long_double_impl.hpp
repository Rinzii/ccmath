#pragma once

#include "../../support/fp/range_result.hpp"
#include "../../types/normalized_float.hpp"
#include "../extended_precision.hpp"
#include "../fmanip/ldexp_impl.hpp"

#include <limits>

namespace ccm::_internal::impl::extended
{
	inline constexpr Pair ln2	 = sum(0xb.17217f7d1cf79acp-4L, -0x3.61c4c67fc0d0950bf0cbcd98d6749d275f2e8cp-68L);
	inline constexpr Pair log2e	 = sum(0x1.71547652b82fe178p+0L, -0x8.2f0025f2dc582ee29510aae452d4b4ee9b5d3p-68L);
	inline constexpr Pair log10e = sum(0x6.f2dec549b9438ca8p-4L, 0x1.aadd557d699ee191f71a30122e4d1011d1f96ap-68L);

	enum class LogBase
	{
		natural,
		two,
		ten
	};

	[[nodiscard]] constexpr Pair log_near_one(long double delta) noexcept
	{
		const Pair z	  = divide({delta, 0.0L}, sum(2.0L, delta));
		const Pair square = multiply(z, z);
		long double tail  = 0.0L;
		for (int k = digits / 5 + 6; k > 5; --k)
		{
			tail = 1.0L / (2 * k + 1) + square.hi * tail;
		}

		Pair series{tail, 0.0L};
		for (int k = 5; k > 0; --k)
		{
			const Pair coefficient = divide({1.0L, 0.0L}, {static_cast<long double>(2 * k + 1), 0.0L});
			series				   = add(coefficient, multiply(square, series));
		}

		return multiply({2.0L * z.hi, 2.0L * z.lo}, add({1.0L, 0.0L}, multiply(square, series)));
	}

	[[nodiscard]] constexpr Pair logarithm(long double x, LogBase base = LogBase::natural) noexcept
	{
		types::NormalizedFloat<long double> normal{x};
		int exponent		 = normal.exponent;
		normal.exponent		 = 0;
		long double mantissa = static_cast<long double>(normal);
		if (mantissa > 0x1.6a09e667f3bcc908b2fb1366ea958p+0L)
		{
			mantissa *= 0.5L;
			++exponent;
		}

		const Pair fraction = log_near_one(mantissa - 1.0L);
		const Pair power{static_cast<long double>(exponent), 0.0L};
		if (base == LogBase::two)
		{
			return add(power, multiply(fraction, log2e));
		}

		const Pair natural = add(multiply(power, ln2), fraction);
		return base == LogBase::ten ? multiply(natural, log10e) : natural;
	}

	[[nodiscard]] constexpr long double log_impl(long double x, LogBase base) noexcept
	{
		const support::fp::FPBits<long double> bits{x};
		if (bits.is_neg() || bits.is_zero() || bits.is_inf_or_nan())
		{
			return support::fp::log_exceptional_result(x);
		}

		return x == 1.0L ? 0.0L : logarithm(x, base).hi;
	}

	[[nodiscard]] constexpr long double log1p_impl(long double x) noexcept
	{
		const support::fp::FPBits<long double> bits{x};
		if (bits.is_inf_or_nan() || bits.is_zero())
		{
			return bits.is_zero() ? x : support::fp::log_exceptional_result(x);
		}

		if (x <= -1.0L)
		{
			return support::fp::log_exceptional_result(x == -1.0L ? 0.0L : x);
		}

		constexpr long double epsilon = std::numeric_limits<long double>::epsilon();
		if (bits.abs().get_val() < epsilon * 0.25L)
		{
			return support::fp::round_with_small_correction(x, types::Sign::NEG);
		}

		if (bits.abs().get_val() <= 0.25L)
		{
			return log_near_one(x).hi;
		}

		if (x > 2.0L / epsilon)
		{
			return logarithm(x).hi;
		}

		const Pair argument = sum(1.0L, x);
		return add(logarithm(argument.hi), {argument.lo / argument.hi, 0.0L}).hi;
	}

	enum class ExpKind
	{
		natural,
		two,
		minus_one
	};

	[[nodiscard]] constexpr long double exponential(Pair x, ExpKind kind, types::Sign sign = types::Sign::POS) noexcept
	{
		const support::fp::FPBits<long double> bits{x.hi};
		if (bits.is_nan())
		{
			return support::fp::nan_from_inputs(x.hi);
		}

		if (bits.is_inf())
		{
			return bits.is_neg() ? (kind == ExpKind::minus_one ? -1.0L : 0.0L) : x.hi;
		}

		if (bits.is_zero())
		{
			return kind == ExpKind::minus_one ? x.hi : (sign.is_neg() ? -1.0L : 1.0L);
		}

		if (bits.abs().get_val() < std::numeric_limits<long double>::epsilon() * 0.125L)
		{
			if (kind == ExpKind::minus_one)
			{
				return support::fp::round_with_small_correction(x.hi, types::Sign::POS);
			}

			const types::Sign correction = bits.sign() == sign ? types::Sign::POS : types::Sign::NEG;
			return support::fp::round_with_small_correction(sign.is_neg() ? -1.0L : 1.0L, correction);
		}

		if (kind == ExpKind::minus_one && x.hi < -digits)
		{
			return support::fp::round_with_small_correction(-1.0L, types::Sign::POS);
		}

		if (x.hi >= 17000.0L)
		{
			return support::fp::overflow_result<long double>(sign);
		}

		if (x.hi <= -17000.0L)
		{
			return support::fp::underflow_result<long double>(sign);
		}

		if (kind == ExpKind::two && x.lo == 0.0L && static_cast<int>(x.hi) == x.hi)
		{
			return ldexp_impl(sign.is_neg() ? -1.0L : 1.0L, static_cast<int>(x.hi));
		}

		const long double powers = kind == ExpKind::two ? x.hi : x.hi * log2e.hi;
		const int k				 = static_cast<int>(powers + (bits.is_neg() ? -0.5L : 0.5L));
		const Pair offset{-static_cast<long double>(k), 0.0L};
		const Pair r	   = kind == ExpKind::two ? multiply(add(x, offset), ln2) : add(x, multiply(offset, ln2));
		long double factor = 1.0L;
		for (int n = digits / 4 + 5; n >= 3; --n)
		{
			factor = 1.0L + r.hi * factor / n;
		}

		const Pair remainder = add(r, multiply(multiply(r, r), {0.5L * factor, 0.0L}));
		if (kind == ExpKind::minus_one && k == 0)
		{
			return remainder.hi;
		}

		const Pair mantissa = add({1.0L, 0.0L}, remainder);
		if (kind == ExpKind::minus_one && k <= digits)
		{
			const long double scale = ldexp_impl(1.0L, k);
			return add({-1.0L, 0.0L}, {mantissa.hi * scale, mantissa.lo * scale}).hi;
		}

		const long double value = sign.is_neg() ? -mantissa.hi : mantissa.hi;
		if (k < std::numeric_limits<long double>::min_exponent)
		{
			return ldexp_range(support::fp::FPBits<long double>{value}, k, mantissa.lo);
		}

		return ldexp_impl(value, k);
	}
} // namespace ccm::_internal::impl::extended

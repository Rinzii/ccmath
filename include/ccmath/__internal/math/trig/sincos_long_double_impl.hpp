#pragma once

#include "../../support/fp/range_result.hpp"
#include "../extended_precision.hpp"
#include "sincos_payne_hanek.hpp"

#include <cerrno>

namespace ccm::_internal::impl::extended
{
	inline constexpr Pair half_pi = sum(0x1.921fb54442d1846ap+0L, -0x7.6733ae8fe47c65dadfb63eeeb306717fbe8828p-68L);

	[[nodiscard]] constexpr Pair reduced_sine(Pair r, Pair square) noexcept
	{
		long double factor = 1.0L;
		for (int k = digits / 6 + 5; k >= 2; --k)
		{
			factor = 1.0L + square.hi * factor / ((2 * k) * (2 * k + 1));
		}

		return add(r, multiply(r, divide(multiply(square, {factor, 0.0L}), {6.0L, 0.0L})));
	}

	[[nodiscard]] constexpr Pair reduced_cosine(Pair square) noexcept
	{
		long double factor = 1.0L;
		for (int k = digits / 6 + 5; k >= 2; --k)
		{
			factor = 1.0L + square.hi * factor / ((2 * k) * (2 * k - 1));
		}

		return add({1.0L, 0.0L}, multiply(square, {factor * 0.5L, 0.0L}));
	}

	enum class TrigKind
	{
		sine,
		cosine
	};

	[[nodiscard]] constexpr long double trig_impl(long double x, TrigKind kind) noexcept
	{
		using Bits = support::fp::FPBits<long double>;
		const Bits bits{x};
		if (bits.is_nan())
		{
			return support::fp::nan_from_inputs(x);
		}

		if (bits.is_inf())
		{
			support::fenv::set_errno_if_required(EDOM);
			support::fenv::raise_except_if_required(CCM_FE_INVALID);
			return Bits::quiet_nan().get_val();
		}

		if (bits.is_zero())
		{
			return kind == TrigKind::cosine ? 1.0L : x;
		}

		const long double magnitude = bits.abs().get_val();
		if (magnitude < (digits == 113 ? 0x1p-57L : 0x1p-33L))
		{
			if (kind == TrigKind::cosine)
			{
				return support::fp::round_with_small_correction(1.0L, types::Sign::NEG);
			}

			const types::Sign toward_zero = bits.is_neg() ? types::Sign::POS : types::Sign::NEG;
			return support::fp::round_with_small_correction(x, toward_zero);
		}

		Pair radians{magnitude, 0.0L};
		unsigned quadrant{};
		if (magnitude > half_pi.hi * 0.5L)
		{
			const auto product = sincos_ph::half_pi_product<256>(bits);
			quadrant		   = sincos_ph::finish_reduction<2>(product, false, radians.hi, &radians.lo);
		}

		const Pair square = negate(multiply(radians, radians));
		const bool swap	  = (quadrant & 1U) != 0;
		if (kind == TrigKind::sine)
		{
			const Pair sine = swap ? reduced_cosine(square) : reduced_sine(radians, square);
			return bits.is_neg() != (quadrant >= 2) ? -sine.hi : sine.hi;
		}

		const Pair cosine = swap ? reduced_sine(radians, square) : reduced_cosine(square);
		return quadrant == 1 || quadrant == 2 ? -cosine.hi : cosine.hi;
	}
} // namespace ccm::_internal::impl::extended

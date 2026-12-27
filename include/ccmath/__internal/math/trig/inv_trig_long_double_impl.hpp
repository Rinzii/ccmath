#pragma once

#include "../../../math/power/__sqrt/kernel.hpp"
#include "../../support/fp/range_result.hpp"
#include "../../types/normalized_float.hpp"
#include "../extended_precision.hpp"
#include "../fmanip/ldexp_impl.hpp"
#include "sincos_long_double_impl.hpp"

namespace ccm::_internal::impl::extended
{
	[[nodiscard]] constexpr Pair square_root(Pair x) noexcept
	{
		const long double root = gen::sqrt_gen(x.hi);
		const Pair error	   = add(x, product(-root, root));
		return sum(root, error.hi / (2.0L * root));
	}

	[[nodiscard]] constexpr Pair first_quadrant(Pair y, Pair x) noexcept
	{
		const bool complement = y.hi > x.hi;
		Pair tangent		  = complement ? divide(x, y) : divide(y, x);
		for (int i = 0; i < 2; ++i)
		{
			const Pair radius = square_root(add({1.0L, 0.0L}, multiply(tangent, tangent)));
			tangent			  = divide(tangent, add({1.0L, 0.0L}, radius));
		}

		const Pair square = negate(multiply(tangent, tangent));
		long double tail  = 0.0L;
		for (int n = digits / 4 + 3; n > 0; --n)
		{
			tail = 1.0L / (2 * n + 1) + square.hi * tail;
		}

		const Pair series = add({1.0L, 0.0L}, multiply(square, {tail, 0.0L}));
		const Pair angle  = multiply({4.0L * tangent.hi, 4.0L * tangent.lo}, series);
		return complement ? add(half_pi, negate(angle)) : angle;
	}

	[[nodiscard]] constexpr long double atan_finite(long double y, long double x) noexcept
	{
		using Bits = support::fp::FPBits<long double>;
		const Bits y_bits{y};
		const Bits x_bits{x};
		const long double ax = x_bits.abs().get_val();
		const long double ay = y_bits.abs().get_val();
		if (y_bits.is_zero())
		{
			return x_bits.is_neg() ? (y_bits.is_neg() ? -2.0L : 2.0L) * half_pi.hi : y;
		}

		const int ex = types::NormalizedFloat<long double>{ax}.exponent;
		const int ey = types::NormalizedFloat<long double>{ay}.exponent;
		if (ey - ex > digits + 2)
		{
			return y_bits.is_neg() ? -half_pi.hi : half_pi.hi;
		}

		if (ex - ey > digits + 2)
		{
			if (x_bits.is_neg())
			{
				return (y_bits.is_neg() ? -2.0L : 2.0L) * half_pi.hi;
			}

			if (ey - ex < std::numeric_limits<long double>::min_exponent - digits - 1)
			{
				return support::fp::underflow_result<long double>(y_bits.sign());
			}

			const long double ratio = y / x;
			if (ratio == 0.0L)
			{
				return support::fp::underflow_result<long double>(y_bits.sign());
			}

			const long double scaled = ldexp_impl(Bits{ratio}.abs().get_val(), ex - ey);
			const Pair residual		 = add({ldexp_impl(ay, -ey), 0.0L}, product(-scaled, ldexp_impl(ax, -ex)));
			const bool positive		 = (residual.hi > 0.0L) != y_bits.is_neg();
			return support::fp::round_with_small_correction(ratio, positive ? types::Sign::POS : types::Sign::NEG);
		}

		const Pair angle = first_quadrant({ldexp_impl(ay, -ex), 0.0L}, {ldexp_impl(ax, -ex), 0.0L});
		const Pair pi{2.0L * half_pi.hi, 2.0L * half_pi.lo};
		const Pair magnitude	= x_bits.is_neg() ? add(pi, negate(angle)) : angle;
		const Pair signed_angle = y_bits.is_neg() ? negate(magnitude) : magnitude;
		return support::fp::round_with_small_correction(signed_angle.hi, signed_angle.lo > 0.0L ? types::Sign::POS : types::Sign::NEG);
	}

	[[nodiscard]] constexpr long double inverse_unit(long double x, bool cosine) noexcept
	{
		const support::fp::FPBits<long double> bits{x};
		const long double ax = bits.abs().get_val();
		if (ax == 1.0L)
		{
			if (cosine)
			{
				return bits.is_neg() ? 2.0L * half_pi.hi : 0.0L;
			}

			return bits.is_neg() ? -half_pi.hi : half_pi.hi;
		}

		if (ax < (digits == 113 ? 0x1p-57L : 0x1p-33L))
		{
			return cosine ? add(half_pi, {-x, 0.0L}).hi : support::fp::round_with_small_correction(x, bits.sign());
		}

		const Pair adjacent = square_root(add({1.0L, 0.0L}, product(-ax, ax)));
		if (cosine)
		{
			const Pair angle = first_quadrant(adjacent, {ax, 0.0L});
			const Pair pi{2.0L * half_pi.hi, 2.0L * half_pi.lo};
			return bits.is_neg() ? add(pi, negate(angle)).hi : angle.hi;
		}

		const Pair angle = first_quadrant({ax, 0.0L}, adjacent);
		return bits.is_neg() ? -angle.hi : angle.hi;
	}
} // namespace ccm::_internal::impl::extended

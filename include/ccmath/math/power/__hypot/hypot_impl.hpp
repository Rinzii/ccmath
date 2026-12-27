/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#pragma once

#include "../../../__internal/math/extended_precision.hpp"
#include "../../../__internal/math/fmanip/ldexp_impl.hpp"
#include "../../../__internal/predef/unlikely.hpp"
#include "../../../__internal/support/bits.hpp"
#include "../../../__internal/support/fenv/fenv_support.hpp"
#include "../../../__internal/support/fenv/host_fenv.hpp"
#include "../../../__internal/support/fenv/rounding_mode.hpp"
#include "../../../__internal/support/fp/fp_bits.hpp"
#include "../../../__internal/support/fp/range_result.hpp"
#include "../../../__internal/support/is_constant_evaluated.hpp"
#include "../../../__internal/types/big_int.hpp"
#include "../../../__internal/types/sign.hpp"
#include "../../basic/__fabs/kernel.hpp"
#include "../../basic/__fabs/policy.hpp"
#include "../../compare/__isinf/kernel.hpp"
#include "../../compare/__isnan/kernel.hpp"
#include "../__sqrt/kernel.hpp"
#include "../__sqrt/policy.hpp"

#include <cerrno>
#include <cstddef>
#include <limits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::impl
{

	// Compare the sum of up to three squared significands with a squared rounding boundary.
	// The exponents are descending. Stop before a left shift if the remaining terms cannot close the gap.
	template <typename Wide>
	constexpr int compare_hypot_squares(const Wide (&squares)[3], const int (&exponents)[3], Wide cutoff, int exp, int precision)
	{
		Wide remaining = cutoff * cutoff;
		for (int i = 0; i < 3; ++i)
		{
			if (squares[i].is_zero())
			{
				continue;
			}

			if (remaining.is_zero())
			{
				return 1;
			}

			Wide term = squares[i];
			if (exp > exponents[i])
			{
				const int shift = exp - exponents[i];
				if (support::bit_width(remaining) + shift > 2 * precision + 2)
				{
					return -1;
				}

				remaining <<= static_cast<std::size_t>(shift);
				exp = exponents[i];
			}
			else
			{
				term <<= static_cast<std::size_t>(exponents[i] - exp);
			}

			if (term > remaining)
			{
				return 1;
			}

			remaining -= term;
		}

		return remaining.is_zero() ? 0 : -1;
	}

	template <typename T>
	constexpr bool hypot_range(T x, T y, T z, T & result)
	{
		using Bits				= support::fp::FPBits<T>;
		using Storage			= typename Bits::storage_type;
		constexpr int fraction	= Bits::fraction_length;
		constexpr int precision = fraction + 1;
		using Wide				= types::UInt<support::bit_ceil(static_cast<std::size_t>(2 * precision + 4))>;
		Bits inputs[]			= {Bits(x).abs(), Bits(y).abs(), Bits(z).abs()};
		for (auto bits : inputs)
		{
			if (bits.is_inf())
			{
				result = Bits::inf().get_val();
				return true;
			}
		}

		for (auto bits : inputs)
		{
			if (bits.is_nan())
			{
				if constexpr (support::fp::deterministic_math)
				{
					result = support::fp::nan_from_inputs(x, y, z);
				}
				else
				{
					result = Bits::quiet_nan(bits.sign(), bits.get_mantissa()).get_val();
				}

				return true;
			}
		}

		for (int i = 1; i < 3; ++i)
		{
			for (int j = i; j > 0 && inputs[j].get_val() > inputs[j - 1].get_val(); --j)
			{
				const Bits tmp = inputs[j];
				inputs[j]	   = inputs[j - 1];
				inputs[j - 1]  = tmp;
			}
		}

		if (inputs[1].is_zero())
		{
			result = inputs[0].get_val();
			return true;
		}

		int exponent = inputs[0].get_explicit_exponent();
		if (!inputs[0].is_subnormal() && exponent < Bits::exponent_bias - 1)
		{
			return false;
		}

		Wide squares[3]{};
		int exponents[3]{};
		for (int i = 0; i < 3; ++i)
		{
			const Wide m(inputs[i].get_explicit_mantissa());
			squares[i]	 = m * m;
			exponents[i] = 2 * (inputs[i].get_explicit_exponent() - fraction);
		}

		// In half-ulp units the midpoint is an integer, even for the least subnormals.
		const auto compare = [&](Storage twice_units)
		{
			return compare_hypot_squares(squares, exponents, Wide(twice_units), 2 * (exponent - fraction - 1), precision);
		};

		constexpr Storage one = Storage(1) << fraction;
		if (compare(one << 2) >= 0)
		{
			++exponent;
		}

		if (exponent > Bits::exponent_bias)
		{
			result = support::fp::overflow_result<T>();
			return true;
		}

		Storage units = 0;
		for (Storage bit = one; bit != 0; bit >>= 1)
		{
			if (compare((units | bit) << 1) >= 0)
			{
				units |= bit;
			}
		}

		const bool inexact = compare(units << 1) != 0;
		if (inexact)
		{
			int mode = support::fenv::get_rounding_mode();
			if (mode == CCM_FE_TONEAREST)
			{
				const int midpoint = compare((units << 1) + 1);
				if (midpoint > 0 || (midpoint == 0 && (units & 1) != 0))
				{
					++units;
				}
			}
			else if (mode == CCM_FE_UPWARD)
			{
				++units;
			}

			if (units < one)
			{
				support::fenv::set_errno_if_required(ERANGE);
			}
		}

		if (units == (one << 1))
		{
			units = one;
			++exponent;
		}

		if (inexact && exponent <= Bits::exponent_bias)
		{
			support::fenv::raise_except_if_required(CCM_FE_INEXACT);
		}

		result = exponent > Bits::exponent_bias
					 ? support::fp::overflow_result<T>()
					 : Bits::create_value(types::Sign::POS, static_cast<Storage>(units < one ? 0 : exponent + Bits::exponent_bias), units).get_val();
		return true;
	}

	[[nodiscard]] constexpr long double hypot_extended(long double x, long double y, long double z) noexcept
	{
		if (long double rounded{}; hypot_range(x, y, z, rounded))
		{
			return rounded;
		}

		using Bits		   = support::fp::FPBits<long double>;
		const int ex	   = Bits{x}.get_exponent();
		const int ey	   = Bits{y}.get_exponent();
		const int ez	   = Bits{z}.get_exponent();
		const int xy	   = ex > ey ? ex : ey;
		const int exponent = xy > ez ? xy : ez;
		const auto square  = [exponent](long double coordinate, int binade) -> extended::Pair
		{
			if (binade < exponent - extended::digits || coordinate == 0.0L)
			{
				return {};
			}

			const long double scaled = ldexp_impl(coordinate, -exponent);
			return extended::product(scaled, scaled);
		};

		const auto squared	   = extended::add(extended::add(square(x, ex), square(y, ey)), square(z, ez));
		const long double root = gen::sqrt_gen(squared.hi);
		const auto error	   = extended::add(squared, extended::product(-root, root));
		return ldexp_impl(root + error.hi / (2.0L * root), exponent);
	}

	template <typename T>
	constexpr T hypot_impl(T x, T y) noexcept
	{
		using fp_bits_t = support::fp::FPBits<T>;
		if constexpr (std::numeric_limits<T>::digits > std::numeric_limits<double>::digits)
		{
			return hypot_extended(x, y, 0.0L);
		}

		if (CCM_UNLIKELY(gen::isinf_gen(x) || gen::isinf_gen(y)))
		{
			return fp_bits_t::inf().get_val();
		}

		if (CCM_UNLIKELY(gen::isnan_gen(x) || gen::isnan_gen(y)))
		{
			if constexpr (support::fp::deterministic_math)
			{
				return support::fp::nan_from_inputs(x, y);
			}
			else
			{
				return x + y;
			}
		}

		x = support::is_constant_evaluated() ? gen::abs(x) : rt::fabs_rt(x);
		y = support::is_constant_evaluated() ? gen::abs(y) : rt::fabs_rt(y);

		if (CCM_UNLIKELY(x == static_cast<T>(0) && y == static_cast<T>(0)))
		{
			return static_cast<T>(0);
		}

		if (y > x)
		{
			const T tmp = x;
			x			= y;
			y			= tmp;
		}

		if (CCM_UNLIKELY(x > fp_bits_t::max_normal().get_val() * static_cast<T>(0.5)))
		{
			if (T rounded{}; hypot_range(x, y, static_cast<T>(0), rounded))
			{
				return rounded;
			}
		}

		const T ratio = y / x;
		const T scale = static_cast<T>(1) + (ratio * ratio);
		return x * (support::is_constant_evaluated() ? gen::sqrt_gen(scale) : rt::sqrt_rt(scale));
	}

} // namespace ccm::_internal::impl

/// \endcond

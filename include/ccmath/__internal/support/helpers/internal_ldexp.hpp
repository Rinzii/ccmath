/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

// Portions of this code was borrowed from the LLVM Project,
// under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#pragma once

#include "ccmath/__internal/predef/unlikely.hpp"
#include "ccmath/__internal/support/fenv/fenv_support.hpp"
#include "ccmath/__internal/support/fenv/host_fenv.hpp"
#include "ccmath/__internal/support/fenv/rounding_mode.hpp"
#include "ccmath/__internal/support/fp/fp_bits.hpp"
#include "ccmath/__internal/support/fp/range_result.hpp"
#include "ccmath/__internal/types/normalized_float.hpp"
#include "ccmath/__internal/types/sign.hpp"

#include <cerrno>
#include <climits>
#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::support::helpers
{

	template <typename T, typename U>
	constexpr std::enable_if_t<std::is_floating_point_v<T> && std::is_integral_v<U>, T> internal_ldexp(T x, U exp)
	{
		using Bits	  = fp::FPBits<T>;
		using Storage = typename Bits::storage_type;
		Bits bits(x);
		if (exp == 0 || bits.is_zero() || bits.is_inf_or_nan())
		{
			return x;
		}

		// Beyond this distance even the smallest or largest finite input is out of range.
		constexpr int limit = Bits::max_biased_exponent + Bits::fraction_length + 1;
		static_assert(limit <= INT_MAX && -limit >= INT_MIN);

		// Make sure that we can safely cast exp to int when not returning early.
		if (CCM_UNLIKELY(exp > limit))
		{
			return fp::overflow_result<T>(bits.sign());
		}

		// Similarly, on the negative side, we return zero early if |exp| is too small.
		if constexpr (std::is_signed_v<U>)
		{
			if (CCM_UNLIKELY(exp < -limit))
			{
				return fp::underflow_result<T>(bits.sign());
			}
		}

		const int biased_exponent = bits.get_biased_exponent();
		const int scaled_exponent = biased_exponent + static_cast<int>(exp);
		if (biased_exponent != 0 && scaled_exponent > 0 && scaled_exponent < Bits::max_biased_exponent)
		{
			bits.set_biased_exponent(static_cast<Storage>(scaled_exponent));
			return bits.get_val();
		}

		types::NormalizedFloat<T> normal(bits);
		normal.exponent += static_cast<int>(exp);
		if (normal.exponent > Bits::exponent_bias)
		{
			return fp::overflow_result<T>(normal.sign);
		}

		const int shift = 1 - Bits::exponent_bias - normal.exponent;
		if (shift <= 0)
		{
			return static_cast<T>(normal);
		}

		// Discarded significand bits distinguish inexact underflow from an exact subnormal.
		Storage units = 0;
		bool round_up = fenv::get_rounding_mode() == (normal.sign.is_neg() ? CCM_FE_DOWNWARD : CCM_FE_UPWARD);
		if (shift <= static_cast<int>(Bits::fraction_length) + 1)
		{
			units					= normal.mantissa >> shift;
			const Storage halfway	= static_cast<Storage>(1U) << (shift - 1);
			const Storage discarded = normal.mantissa & ((halfway - 1) | halfway);
			if (discarded == 0)
			{
				return Bits::create_value(normal.sign, 0, units).get_val();
			}

			if (fenv::get_rounding_mode() == CCM_FE_TONEAREST)
			{
				round_up = discarded > halfway || (discarded == halfway && (units & 1) != 0);
			}
		}

		units += static_cast<Storage>(round_up);
		if (units == normal.ONE)
		{
			fenv::raise_except_if_required(CCM_FE_INEXACT);
			return Bits::min_normal(normal.sign).get_val();
		}

		fenv::set_errno_if_required(ERANGE);
		fenv::raise_except_if_required(CCM_FE_UNDERFLOW | CCM_FE_INEXACT);
		return Bits::create_value(normal.sign, 0, units).get_val();
	}

	template <typename T, typename U>
	constexpr T constexpr_ldexp(T x, U exp)
	{
		return internal_ldexp(x, exp);
	}

} // namespace ccm::_internal::support::helpers

/// \endcond

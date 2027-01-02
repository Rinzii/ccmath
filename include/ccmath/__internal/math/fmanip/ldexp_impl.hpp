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

#include "../../config/abi.hpp"
#include "../../cpp/type_traits.hpp"
#include "../../predef/unlikely.hpp" // IWYU pragma: keep
#include "../../support/fenv/fenv_support.hpp"
#include "../../support/fenv/host_fenv.hpp" // IWYU pragma: keep
#include "../../support/fenv/rounding_mode.hpp"
#include "../../support/fp/fp_bits.hpp"
#include "../../support/fp/range_result.hpp"
#include "../../support/is_constant_evaluated.hpp"
#include "../../types/normalized_float.hpp"
#include "../accel/scalar.hpp"

#include <cerrno>
#include <climits>

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace impl
	{
		template <typename T, typename U>
		constexpr T ldexp_range(support::fp::FPBits<T> bits, U exp, T magnitude_tail = T{0})
		{
			using Bits	  = support::fp::FPBits<T>;
			using Storage = typename Bits::storage_type;
			if (bits.is_nan())
			{
				return support::fp::nan_from_inputs(bits.get_val());
			}

			// Check NaNs first since Clang can turn the zero test into a floating-point comparison.
			if (exp == 0 || bits.is_inf() || bits.is_zero())
			{
				return bits.get_val();
			}

			// Beyond this distance even the smallest or largest finite input is out of range.
			constexpr int limit = Bits::max_biased_exponent + Bits::fraction_length + 1;
			static_assert(limit <= INT_MAX && -limit >= INT_MIN);

			// Make sure that we can safely cast exp to int when not returning early.
			if (CCM_UNLIKELY(exp > limit))
			{
				return support::fp::overflow_result<T>(bits.sign());
			}

			// Similarly, on the negative side, we return zero early if |exp| is too small.
			if constexpr (cpp::is_signed_v<U>)
			{
				if (CCM_UNLIKELY(exp < -limit))
				{
					return support::fp::underflow_result<T>(bits.sign());
				}
			}

			types::NormalizedFloat<T> normal(bits);
			normal.exponent += static_cast<int>(exp);
			if (normal.exponent > Bits::exponent_bias)
			{
				return support::fp::overflow_result<T>(normal.sign);
			}

			const int shift = 1 - Bits::exponent_bias - normal.exponent;
			if (shift <= 0)
			{
				return static_cast<T>(normal);
			}

			// Discarded significand bits distinguish inexact underflow from an exact subnormal.
			Storage units = 0;
			bool round_up = support::fenv::get_rounding_mode() == (normal.sign.is_neg() ? CCM_FE_DOWNWARD : CCM_FE_UPWARD);
			if (shift <= static_cast<int>(Bits::fraction_length) + 1)
			{
				units					= normal.mantissa >> shift;
				const Storage halfway	= static_cast<Storage>(1U) << (shift - 1);
				const Storage discarded = normal.mantissa & ((halfway - 1) | halfway);
				if (discarded == 0 && magnitude_tail == 0)
				{
					return Bits::create_value(normal.sign, 0, units).get_val();
				}

				if (support::fenv::rounding_mode_is_round_to_nearest())
				{
					const bool above_tie = magnitude_tail > 0 || (magnitude_tail == 0 && (units & 1) != 0);
					round_up			 = discarded > halfway || (discarded == halfway && above_tie);
				}
				else if (discarded == 0 && magnitude_tail < 0)
				{
					--units;
				}
			}

			units += static_cast<Storage>(round_up);
			if (units == normal.ONE)
			{
				support::fenv::raise_except_if_required(CCM_FE_INEXACT);
				return Bits::min_normal(normal.sign).get_val();
			}

			support::fenv::report_error(ERANGE, CCM_FE_UNDERFLOW | CCM_FE_INEXACT);
			return Bits::create_value(normal.sign, 0, units).get_val();
		}

		template <typename T, typename U>
		[[nodiscard]] constexpr bool can_scale_normal(support::fp::FPBits<T> bits, U exp)
		{
			using Bits	= support::fp::FPBits<T>;
			using Shift = cpp::common_type_t<int, U>;

			// Bound the shift before narrowing so normal scaling needs only an exponent edit.
			const int biased = bits.get_biased_exponent();
			const auto lower = static_cast<Shift>(cpp::is_signed_v<U> ? 1 - biased : 0);
			const auto upper = static_cast<Shift>(Bits::max_biased_exponent - biased);
			return bits.is_normal() && exp >= lower && exp < upper;
		}

		template <typename T, typename U>
		constexpr cpp::enable_if_t<cpp::is_floating_point_v<T> && cpp::is_integral_v<U>, T> ldexp_impl(T x, U exp)
		{
			using Bits = support::fp::FPBits<T>;
			Bits bits(x);
			if (can_scale_normal(bits, exp))
			{
				if constexpr (rt::ScalarMath<T>::available)
				{
					if (rt::use_native_math())
					{
						return rt::ScalarMath<T>::template add_bits<Bits::fraction_length>(rt::scalar_input(x), static_cast<int>(exp));
					}
				}

				bits.set_biased_exponent(static_cast<typename Bits::storage_type>(bits.get_biased_exponent() + static_cast<int>(exp)));
				return bits.get_val();
			}

			return ldexp_range(bits, exp);
		}
	} // namespace impl

CCM_END_INTERNAL_NAMESPACE

/// \endcond

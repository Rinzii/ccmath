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

#include "../../config/abi.hpp"
#include "../../cpp/limits.hpp"
#include "../../cpp/type_traits.hpp"
#include "../../support/fp/narrow_eval.hpp"
#include "../../support/fp/range_result.hpp"
#include "../../types/fp_types.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace impl
	{
		[[nodiscard]] constexpr double narrow_eval(ccm::double_t value) noexcept
		{
			return support::fp::narrow_eval(static_cast<double>(value));
		}

		// Classify the argument before the polynomial can overflow in constant evaluation.
		template <bool MinusOne, typename T>
		[[nodiscard]] constexpr bool constant_exp_special(T x, T & result) noexcept
		{
			const support::fp::FPBits<T> bits(x);
			if (bits.is_nan())
			{
				result = support::fp::nan_from_inputs(x);
				return true;
			}

			if (!bits.is_finite())
			{
				constexpr T at_negative_infinity = MinusOne ? static_cast<T>(-1) : static_cast<T>(0);
				result							 = bits.is_neg() ? at_negative_infinity : x;
				return true;
			}

			// Last representable input at or below log(max).
			constexpr T last_finite = cpp::is_same_v<T, float> ? static_cast<T>(0x1.62e42ep6F) : static_cast<T>(0x1.62e42fefa39efp9);
			if (x > last_finite)
			{
				result = support::fp::constant_overflow<T>();
				return true;
			}

			if constexpr (MinusOne)
			{
				// Below -64, exp(x) is less than half an ulp at -1 for both binary32 and binary64.
				if (x < static_cast<T>(-64))
				{
					const int mode = support::fenv::constant_eval_rounding_mode();
					result = mode == CCM_FE_UPWARD || mode == CCM_FE_TOWARDZERO ? -static_cast<T>(1) + cpp::numeric_limits<T>::epsilon() / static_cast<T>(2)
																				: -static_cast<T>(1);
					return true;
				}

				if (support::fp::constant_inexact_subnormal(x))
				{
					result = x;
					return true;
				}
			}
			else
			{
				// Largest representable inputs at or below log(denorm_min / 2) and below log(min).
				constexpr T rounds_to_zero = cpp::is_same_v<T, float> ? static_cast<T>(-0x1.9fe36ap6F) : static_cast<T>(-0x1.74910d52d3052p9);
				constexpr T last_tiny	   = cpp::is_same_v<T, float> ? static_cast<T>(-0x1.5d58a0p6F) : static_cast<T>(-0x1.6232bdd7abcd3p9);
				if (x <= rounds_to_zero)
				{
					result = support::fp::constant_underflow<T>();
					return true;
				}

				if (x <= last_tiny)
				{
					support::fenv::set_errno_if_required(ERANGE);
				}
			}

			return false;
		}
	} // namespace impl

CCM_END_INTERNAL_NAMESPACE

/// \endcond

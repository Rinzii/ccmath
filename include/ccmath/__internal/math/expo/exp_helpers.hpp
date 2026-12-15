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

#include "../../support/bits.hpp"
#include "../../support/fp/range_result.hpp"

#include <cfloat>
#include <limits>
#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::impl
{

#if FLT_EVAL_METHOD == 1
	// check if the type is the same as float
	template <typename T>
	inline constexpr bool check_excess_precision = std::is_same_v<T, float>;
#else
	// check if the type is the same as float or double
	template <typename T>
	inline constexpr bool check_excess_precision = std::is_same_v<T, float> || std::is_same_v<T, double>;
#endif

	// Classify the argument before the polynomial can overflow in constant evaluation.
	template <bool MinusOne, typename T>
	[[nodiscard]] constexpr bool constant_exp_special(T x, T & result) noexcept
	{
		const support::fp::FPBits<T> bits(x);
		if (bits.is_nan())
		{
			result = support::fp::FPBits<T>::quiet_nan().get_val();
			return true;
		}

		if (!bits.is_finite())
		{
			constexpr T at_negative_infinity = MinusOne ? static_cast<T>(-1) : static_cast<T>(0);
			result							 = bits.is_neg() ? at_negative_infinity : x;
			return true;
		}

		// Last representable input at or below log(max).
		constexpr T last_finite = std::is_same_v<T, float> ? static_cast<T>(0x1.62e42ep6F) : static_cast<T>(0x1.62e42fefa39efp9);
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
				result		   = mode == CCM_FE_UPWARD || mode == CCM_FE_TOWARDZERO ? -static_cast<T>(1) + std::numeric_limits<T>::epsilon() / static_cast<T>(2)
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
			constexpr T rounds_to_zero = std::is_same_v<T, float> ? static_cast<T>(-0x1.9fe36ap6F) : static_cast<T>(-0x1.74910d52d3052p9);
			constexpr T last_tiny	   = std::is_same_v<T, float> ? static_cast<T>(-0x1.5d58a0p6F) : static_cast<T>(-0x1.6232bdd7abcd3p9);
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

	template <typename T>
	constexpr T narrow_eval(T x)
	{
#if FLT_EVAL_METHOD == 0
		return x;
#else // TODO: Not sure if this works correctly on non-FLT_EVAL_METHOD == 0 systems. Needs testing.
		T math_narrow_eval_tmp = x;
		if constexpr (check_excess_precision<T>)
		{
			volatile T volatile_tmp = _internal::support::bit_cast<volatile T>(math_narrow_eval_tmp);
			math_narrow_eval_tmp	= volatile_tmp;
		}

		return math_narrow_eval_tmp;
#endif
	}

} // namespace ccm::_internal::impl

/// \endcond

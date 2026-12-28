/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

/**
 * \file ccmath/math/misc/lerp.hpp
 * \ingroup misc
 * \brief Linear interpolation and extrapolation.
 */

#pragma once

#include "../../__internal/support/cmath_result.hpp"
#include "__lerp/kernel.hpp"

#include <limits>
#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup misc
	 * \{
	 */

	/**
	 * \brief Interpolates linearly between two floating-point values.
	 * \tparam T Floating-point type of the arguments and result.
	 * \param a Value at t = 0.
	 * \param b Value at t = 1.
	 * \param t Interpolation factor. Values outside [0, 1] extrapolate.
	 * \return The interpolated or extrapolated value at t.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	CCM_ALWAYS_INLINE constexpr T lerp(T a, T b, T t) noexcept
	{
		return _internal::gen::lerp_gen<T, _internal::support::fp::dispatch_fma<T>>(a, b, t);
	}

	/**
	 * \brief Interpolates after converting all arguments to a common floating-point type.
	 * \tparam T Arithmetic type of a.
	 * \tparam U Arithmetic type of b.
	 * \tparam V Arithmetic type of t.
	 * \param a Value at t = 0.
	 * \param b Value at t = 1.
	 * \param t Interpolation factor. Values outside [0, 1] extrapolate.
	 * \return The value at t in the common floating-point type.
	 */
	template <typename T, typename U, typename V>
	CCM_ALWAYS_INLINE constexpr auto lerp(T a, U b, V t) noexcept -> _internal::support::cmath_result_t<T, U, V>
	{
		using result_type = _internal::support::cmath_result_t<T, U, V>;
		const auto first  = _internal::support::cmath_promote<result_type>(a);
		const auto last	  = _internal::support::cmath_promote<result_type>(b);
		const auto weight = _internal::support::cmath_promote<result_type>(t);

		constexpr int digits = std::numeric_limits<result_type>::digits;
		if constexpr (std::is_integral_v<T> && std::is_integral_v<U> && std::numeric_limits<T>::digits < digits && std::numeric_limits<U>::digits < digits)
		{
			if (weight == 0)
			{
				return first;
			}

			if (weight == 1 || (first == last && !_internal::gen::isnan_gen(weight)))
			{
				return last;
			}

			return _internal::support::fp::dispatch_fma(weight, last - first, first);
		}

		return lerp(first, last, weight);
	}

	/**
	 * \}
	 */

} // namespace ccm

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

#include "../../__internal/config/abi.hpp"
#include "../../__internal/cpp/limits.hpp"
#include "../../__internal/cpp/type_traits.hpp"
#include "../../__internal/support/cmath_result.hpp"
#include "__lerp/kernel.hpp"

CCM_BEGIN_NAMESPACE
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
	template <typename T, _internal::cpp::enable_if_floating_point_t<T> = true>
	CCM_ALWAYS_INLINE constexpr T lerp(T a, T b, T t) noexcept
	{
		using result_type = _internal::cpp::remove_cv_t<T>;
		return _internal::gen::lerp_gen<result_type, _internal::support::fp::dispatch_fma<result_type>>(a, b, t);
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
	template <typename T, typename U, typename V, typename = _internal::support::enable_if_mixed_arithmetic_t<T, U, V>>
	CCM_ALWAYS_INLINE constexpr auto lerp(T a, U b, V t) noexcept
	{
		using result_type = _internal::support::cmath_result_t<T, U, V>;
		const auto first  = _internal::support::cmath_promote<result_type>(a);
		const auto last	  = _internal::support::cmath_promote<result_type>(b);
		const auto weight = _internal::support::cmath_promote<result_type>(t);

		constexpr int digits = _internal::cpp::numeric_limits<result_type>::digits;
		if constexpr (_internal::cpp::is_integral_v<T> && _internal::cpp::is_integral_v<U> && _internal::cpp::numeric_limits<T>::digits < digits &&
					  _internal::cpp::numeric_limits<U>::digits < digits)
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

#ifndef CCM_DOXYGEN
	template <typename T, typename U, typename V, _internal::support::enable_if_same_floating_t<T, U, V> = true>
	constexpr T lerp(T a, T b, V t) noexcept
	{
		return ccm::lerp<T>(a, b, t);
	}
#endif

CCM_END_NAMESPACE

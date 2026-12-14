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

#include "ccmath/__internal/support/cmath_result.hpp"
#include "ccmath/math/compare/__isnan/kernel.hpp"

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
	constexpr T lerp(T a, T b, T t) noexcept
	{
		if (_internal::gen::isnan_gen(a) || _internal::gen::isnan_gen(b) || _internal::gen::isnan_gen(t))
		{
			return a + b + t;
		}

		if ((a <= 0 && b >= 0) || (a >= 0 && b <= 0))
		{
			return t * b + (1 - t) * a;
		}

		if (t == 1)
		{
			return b;
		}

		const T x = a + t * (b - a);
		if ((t > 1) == (b > a))
		{
			return b < x ? x : b;
		}

		return x < b ? x : b;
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
	template <typename T, typename U, typename V, _internal::support::enable_if_arithmetic_t<T, U, V> = true>
	constexpr auto lerp(T a, U b, V t) noexcept -> _internal::support::cmath_result_t<T, U, V>
	{
		using result_type = _internal::support::cmath_result_t<T, U, V>;
		return lerp(static_cast<result_type>(a), static_cast<result_type>(b), static_cast<result_type>(t));
	}

	/**
	 * \brief Interpolates using the original CCMath implementation.
	 * \tparam T Arithmetic type of the arguments and result.
	 * \param a Value at t = 0.
	 * \param b Value at t = 1.
	 * \param t Interpolation factor. Values outside [0, 1] extrapolate.
	 * \return The value at t in the argument type.
	 * \deprecated Use ccm::lerp instead.
	 */
	template <typename T>
	[[maybe_unused]] [[deprecated(
		"Do not use ccm::lerp_old it is only being kept as a fallback until ccm::lerp has been validated as conforming to std::lerp")]] constexpr T
	old_lerp(T a, T b, T t) noexcept
	{
		if ((a <= 0 && b >= 0) || (a >= 0 && b <= 0))
		{
			return t * b + (1 - t) * a;
		}

		if (t == 1)
		{
			return b;
		}

		const T x = a + t * (b - a);
		if ((t > 1) == (b > a))
		{
			return b < x ? x : b;
		}

		return x < b ? x : b;
	}

	/**
	 * \}
	 */

} // namespace ccm

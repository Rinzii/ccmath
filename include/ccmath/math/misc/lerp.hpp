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
#include "../../__internal/support/fp/range_result.hpp"
#include "../compare/__isnan/kernel.hpp"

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
			if constexpr (_internal::support::fp::deterministic_math)
			{
				return _internal::support::fp::nan_from_inputs(a, b, t);
			}
			else
			{
				return a + b + t;
			}
		}

		if ((a <= 0 && b >= 0) || (a >= 0 && b <= 0))
		{
			return _internal::support::fp::deterministic_result(t * b + (1 - t) * a, a, b, t);
		}

		if (t == 1)
		{
			return b;
		}

		const T x = _internal::support::fp::deterministic_result(a + t * (b - a), a, b, t);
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
	template <typename T, typename U, typename V>
	constexpr auto lerp(T a, U b, V t) noexcept -> _internal::support::cmath_result_t<T, U, V>
	{
		using result_type = _internal::support::cmath_result_t<T, U, V>;
		return lerp(_internal::support::cmath_promote<result_type>(a),
					_internal::support::cmath_promote<result_type>(b),
					_internal::support::cmath_promote<result_type>(t));
	}

	/**
	 * \}
	 */

} // namespace ccm

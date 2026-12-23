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
 * \file ccmath/math/trig/atan2.hpp
 * \ingroup trig
 * \brief Angles from Cartesian coordinates.
 */

#pragma once

#include "../../__internal/math/trig/atan_impl.hpp"
#include "../../__internal/support/cmath_result.hpp"

#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup trig
	 * \{
	 */

	/**
	 * \brief Computes the angle from the positive x-axis to the point (x, y).
	 * \tparam T Floating-point type of the arguments and result.
	 * \param y Vertical coordinate.
	 * \param x Horizontal coordinate.
	 * \return An angle in [-π, π] radians, with the quadrant determined by both signs.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T atan2(T y, T x)
	{
		return _internal::impl::atan2_impl(y, x);
	}

	/**
	 * \brief Computes the angle after converting both coordinates to a common floating-point type.
	 * \tparam Arithmetic1 Arithmetic type of the vertical coordinate.
	 * \tparam Arithmetic2 Arithmetic type of the horizontal coordinate.
	 * \param y Vertical coordinate.
	 * \param x Horizontal coordinate.
	 * \return The angle in radians in the common floating-point type.
	 */
	template <typename Arithmetic1, typename Arithmetic2>
	constexpr auto atan2(Arithmetic1 y, Arithmetic2 x) -> _internal::support::cmath_result_t<Arithmetic1, Arithmetic2>
	{
		using result_type = _internal::support::cmath_result_t<Arithmetic1, Arithmetic2>;
		return ccm::atan2<result_type>(_internal::support::cmath_promote<result_type>(y), _internal::support::cmath_promote<result_type>(x));
	}

	/**
	 * \brief Single-precision form of ccm::atan2.
	 * \param y Vertical coordinate.
	 * \param x Horizontal coordinate.
	 * \return The angle in radians as a float.
	 */
	constexpr float atan2f(float y, float x)
	{
		return ccm::atan2<float>(y, x);
	}

	/**
	 * \brief Long double form of ccm::atan2.
	 * \param y Vertical coordinate.
	 * \param x Horizontal coordinate.
	 * \return The angle in radians as a long double.
	 */
	constexpr long double atan2l(long double y, long double x)
	{
		return ccm::atan2<long double>(y, x);
	}

	/**
	 * \}
	 */

} // namespace ccm

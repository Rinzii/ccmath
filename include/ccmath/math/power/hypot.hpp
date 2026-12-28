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
 * \file ccmath/math/power/hypot.hpp
 * \ingroup power
 * \brief Euclidean length in two or three dimensions.
 */

#pragma once

#include "../../__internal/predef/attributes/always_inline.hpp"
#include "../../__internal/support/cmath_result.hpp"
#include "__hypot/kernel.hpp"

#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup power
	 * \{
	 */

	/**
	 * \brief Computes the distance from the origin to a point in the plane.
	 * \tparam T Floating-point type of both coordinates and the result.
	 * \param x First coordinate.
	 * \param y Second coordinate.
	 * \return The square root of the sum of the squared coordinates.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	CCM_ALWAYS_INLINE constexpr T hypot(T x, T y) noexcept
	{
		return _internal::impl::length(x, y);
	}

	/**
	 * \brief Computes a planar distance after conversion to a common floating-point type.
	 * \tparam Arithmetic1 Arithmetic type of x.
	 * \tparam Arithmetic2 Arithmetic type of y.
	 * \param x First coordinate.
	 * \param y Second coordinate.
	 * \return The length in the common floating-point type.
	 */
	template <typename Arithmetic1, typename Arithmetic2>
	constexpr auto hypot(Arithmetic1 x, Arithmetic2 y) noexcept -> _internal::support::cmath_result_t<Arithmetic1, Arithmetic2>
	{
		using shared_type = _internal::support::cmath_result_t<Arithmetic1, Arithmetic2>;
		return ccm::hypot(_internal::support::cmath_promote<shared_type>(x), _internal::support::cmath_promote<shared_type>(y));
	}

	/**
	 * \brief Computes the distance from the origin to a point in three dimensions.
	 * \param x First coordinate.
	 * \param y Second coordinate.
	 * \param z Third coordinate.
	 * \return The Euclidean length as a float.
	 */
	constexpr float hypot(float x, float y, float z) noexcept
	{
		return _internal::impl::length(x, y, z);
	}

	/**
	 * \brief Computes the distance from the origin to a point in three dimensions.
	 * \param x First coordinate.
	 * \param y Second coordinate.
	 * \param z Third coordinate.
	 * \return The Euclidean length as a double.
	 */
	constexpr double hypot(double x, double y, double z) noexcept
	{
		return _internal::impl::length(x, y, z);
	}

	/**
	 * \brief Computes the distance from the origin to a point in three dimensions.
	 * \param x First coordinate.
	 * \param y Second coordinate.
	 * \param z Third coordinate.
	 * \return The Euclidean length as a long double.
	 */
	constexpr long double hypot(long double x, long double y, long double z) noexcept
	{
		return _internal::impl::length(x, y, z);
	}

	/**
	 * \brief Computes a three-dimensional distance after conversion to a common floating-point type.
	 * \tparam Arithmetic1 Arithmetic type of x.
	 * \tparam Arithmetic2 Arithmetic type of y.
	 * \tparam Arithmetic3 Arithmetic type of z.
	 * \param x First coordinate.
	 * \param y Second coordinate.
	 * \param z Third coordinate.
	 * \return The length in the common floating-point type.
	 */
	template <typename Arithmetic1, typename Arithmetic2, typename Arithmetic3>
	constexpr auto hypot(Arithmetic1 x, Arithmetic2 y, Arithmetic3 z) noexcept -> _internal::support::cmath_result_t<Arithmetic1, Arithmetic2, Arithmetic3>
	{
		using shared_type = _internal::support::cmath_result_t<Arithmetic1, Arithmetic2, Arithmetic3>;
		return ccm::hypot(_internal::support::cmath_promote<shared_type>(x),
						  _internal::support::cmath_promote<shared_type>(y),
						  _internal::support::cmath_promote<shared_type>(z));
	}

	/**
	 * \brief Single-precision form of the two-argument ccm::hypot.
	 * \param x First coordinate.
	 * \param y Second coordinate.
	 * \return The Euclidean length as a float.
	 */
	constexpr float hypotf(float x, float y) noexcept
	{
		return ccm::hypot(x, y);
	}

	/**
	 * \brief Long double form of the two-argument ccm::hypot.
	 * \param x First coordinate.
	 * \param y Second coordinate.
	 * \return The Euclidean length as a long double.
	 */
	constexpr long double hypotl(long double x, long double y) noexcept
	{
		return ccm::hypot(x, y);
	}

	/**
	 * \}
	 */

} // namespace ccm

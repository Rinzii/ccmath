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
 * \file ccmath/math/basic/min.hpp
 * \ingroup basic
 * \brief Selection of the smaller of two values.
 */

#pragma once

#include "../../__internal/config/abi.hpp"
#include "../../__internal/cpp/type_traits.hpp"
#include "../../__internal/support/cmath_result.hpp"
#include "__min/kernel.hpp"

CCM_BEGIN_NAMESPACE
	/**
	 * \addtogroup basic
	 * \{
	 */

	/**
	 * \brief Selects the smaller of two values of the same type.
	 * \tparam T Type of both arguments and the result.
	 * \param x First value.
	 * \param y Second value.
	 * \return The smaller value or the numeric value if exactly one argument is NaN.
	 */
	template <typename T>
	constexpr T min(const T x, const T y) noexcept
	{
		return _internal::gen::min(x, y);
	}

	/**
	 * \brief Compares two values after converting them to their common type.
	 * \tparam T Type of x.
	 * \tparam U Type of y.
	 * \param x First value.
	 * \param y Second value.
	 * \return The smaller value in the common type.
	 */
	template <typename T, typename U, typename = _internal::support::enable_if_mixed_t<_internal::cpp::common_type_t<T, U>, T, U>>
	constexpr auto min(const T x, const U y) noexcept
	{
		// Find the common type of the two arguments
		using shared_type = _internal::cpp::common_type_t<T, U>;

		// Then cast the arguments to the common type and call the single argument version
		return static_cast<shared_type>(min<shared_type>(_internal::support::cmath_promote<shared_type>(x), _internal::support::cmath_promote<shared_type>(y)));
	}

	/**
	 * \brief Selects the smaller of two floating-point values.
	 * \tparam Real Floating-point type of the arguments and result.
	 * \param x First value.
	 * \param y Second value.
	 * \return The smaller value or the numeric value if exactly one argument is NaN.
	 */
	template <typename Real, _internal::cpp::enable_if_floating_point_t<Real> = true>
	constexpr Real fmin(const Real x, const Real y) noexcept
	{
		return min<Real>(x, y);
	}

	/**
	 * \brief Selects the smaller value after conversion to a common floating-point type.
	 * \tparam T Arithmetic type of x.
	 * \tparam U Arithmetic type of y.
	 * \param x First value.
	 * \param y Second value.
	 * \return The minimum in the common floating-point type.
	 */
	template <typename T, typename U, typename = _internal::support::enable_if_mixed_arithmetic_t<T, U>>
	constexpr auto fmin(const T x, const U y) noexcept
	{
		// Find the common type of the two arguments
		using shared_type = _internal::support::cmath_result_t<T, U>;

		// Then cast the arguments to the common type and call the single argument version
		return min<shared_type>(_internal::support::cmath_promote<shared_type>(x), _internal::support::cmath_promote<shared_type>(y));
	}

	/**
	 * \}
	 */

#ifndef CCM_DOXYGEN
	template <typename T, typename U, _internal::support::enable_if_same_t<T, U> = true>
	constexpr T min(T x, T y) noexcept
	{
		return ccm::min<T>(x, y);
	}

	template <typename T, typename U, _internal::support::enable_if_same_floating_t<T, U> = true>
	constexpr T fmin(T x, T y) noexcept
	{
		return ccm::fmin<T>(x, y);
	}
#endif

CCM_END_NAMESPACE

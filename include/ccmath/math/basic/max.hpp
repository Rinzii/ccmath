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
 * \file ccmath/math/basic/max.hpp
 * \ingroup basic
 * \brief Selection of the larger of two values.
 */

#pragma once

#include "../../__internal/config/abi.hpp"
#include "../../__internal/cpp/type_traits.hpp"
#include "../../__internal/support/cmath_result.hpp"
#include "__max/kernel.hpp"

CCM_BEGIN_NAMESPACE
	/**
	 * \addtogroup basic
	 * \{
	 */

	/**
	 * \brief Selects the larger of two values of the same type.
	 * \tparam T Type of both arguments and the result.
	 * \param x First value.
	 * \param y Second value.
	 * \return The larger value or the numeric value if exactly one argument is NaN.
	 */
	template <typename T>
	constexpr T max(T x, T y) noexcept
	{
		return _internal::gen::max(x, y);
	}

	/**
	 * \brief Compares two values after converting them to their common type.
	 * \tparam T Type of x.
	 * \tparam U Type of y.
	 * \param x First value.
	 * \param y Second value.
	 * \return The larger value in the common type.
	 */
	template <typename T, typename U, typename = _internal::support::enable_if_mixed_t<_internal::cpp::common_type_t<T, U>, T, U>>
	constexpr auto max(T x, U y) noexcept
	{
		// Find the common type of the two arguments
		using shared_type = _internal::cpp::common_type_t<T, U>;

		// Then cast the arguments to the common type and call the single argument version
		return static_cast<shared_type>(max(_internal::support::cmath_promote<shared_type>(x), _internal::support::cmath_promote<shared_type>(y)));
	}

	/**
	 * \brief Selects the larger of two floating-point values.
	 * \tparam T Floating-point type of both arguments and the result.
	 * \param x First value.
	 * \param y Second value.
	 * \return The larger value or the numeric value if exactly one argument is NaN.
	 */
	template <typename T, _internal::cpp::enable_if_floating_point_t<T> = true>
	constexpr T fmax(T x, T y) noexcept
	{
		return max<T>(x, y);
	}

	/**
	 * \brief Selects the larger value after conversion to a common floating-point type.
	 * \tparam T Arithmetic type of x.
	 * \tparam U Arithmetic type of y.
	 * \param x First value.
	 * \param y Second value.
	 * \return The maximum in the common floating-point type.
	 */
	template <typename T, typename U, typename = _internal::support::enable_if_mixed_arithmetic_t<T, U>>
	constexpr auto fmax(T x, U y) noexcept
	{
		// Find the common type of the two arguments
		using shared_type = _internal::support::cmath_result_t<T, U>;

		// Then cast the arguments to the common type and call the single argument version
		return max<shared_type>(_internal::support::cmath_promote<shared_type>(x), _internal::support::cmath_promote<shared_type>(y));
	}

	/**
	 * \brief Single-precision form of ccm::fmax.
	 * \param x First value.
	 * \param y Second value.
	 * \return The maximum as a float.
	 */
	constexpr float fmaxf(float x, float y) noexcept
	{
		return fmax<float>(x, y);
	}

	/**
	 * \brief Long double form of ccm::fmax.
	 * \param x First value.
	 * \param y Second value.
	 * \return The maximum as a long double.
	 */
	constexpr long double fmaxl(long double x, long double y) noexcept
	{
		return fmax<long double>(x, y);
	}

	/**
	 * \}
	 */

#ifndef CCM_DOXYGEN
	template <typename T, typename U, _internal::support::enable_if_same_t<T, U> = true>
	constexpr T max(T x, T y) noexcept
	{
		return ccm::max<T>(x, y);
	}

	template <typename T, typename U, _internal::support::enable_if_same_floating_t<T, U> = true>
	constexpr T fmax(T x, T y) noexcept
	{
		return ccm::fmax<T>(x, y);
	}
#endif

CCM_END_NAMESPACE

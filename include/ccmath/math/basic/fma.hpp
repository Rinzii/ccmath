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
 * \file ccmath/math/basic/fma.hpp
 * \ingroup basic
 * \brief Fused multiply-add for floating-point and integer arguments.
 */

#pragma once

#include "../../__internal/support/cmath_result.hpp"
#include "../../__internal/support/fp/fma.hpp"

#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup basic
	 * \{
	 */

	/**
	 * \brief Multiplies two floating-point values and adds a third before rounding.
	 * \tparam T Floating-point type of the arguments and result.
	 * \param x First factor.
	 * \param y Second factor.
	 * \param z Addend.
	 * \return The value of x times y plus z rounded once to T.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T fma(T x, T y, T z) noexcept // NOLINT(bugprone-exception-escape)
	{
		return _internal::support::fp::dispatch_fma(x, y, z);
	}

	/**
	 * \brief Performs a fused multiply-add after conversion to a common floating-point type.
	 * \tparam T Arithmetic type of the first factor.
	 * \tparam U Arithmetic type of the second factor.
	 * \tparam V Arithmetic type of the addend.
	 * \param x First factor.
	 * \param y Second factor.
	 * \param z Addend.
	 * \return The fused result in the common floating-point type.
	 */
	template <typename T, typename U, typename V>
	constexpr auto fma(T x, U y, V z) noexcept -> _internal::support::cmath_result_t<T, U, V>
	{
		using shared_type = _internal::support::cmath_result_t<T, U, V>;
		return ccm::fma<shared_type>(_internal::support::cmath_promote<shared_type>(x),
									 _internal::support::cmath_promote<shared_type>(y),
									 _internal::support::cmath_promote<shared_type>(z));
	}

	/**
	 * \brief Double-precision form of ccm::fma.
	 * \param x First factor.
	 * \param y Second factor.
	 * \param z Addend.
	 * \return The value of x times y plus z rounded once to double.
	 */
	constexpr double fma(double x, double y, double z) noexcept
	{
		return ccm::fma<double>(x, y, z);
	}

	/**
	 * \brief Single-precision form of ccm::fma.
	 * \param x First factor.
	 * \param y Second factor.
	 * \param z Addend.
	 * \return The value of x times y plus z rounded once to float.
	 */
	constexpr float fmaf(float x, float y, float z) noexcept
	{
		return ccm::fma<float>(x, y, z);
	}

	/**
	 * \brief Long double form of ccm::fma.
	 * \param x First factor.
	 * \param y Second factor.
	 * \param z Addend.
	 * \return The value of x times y plus z rounded once to long double.
	 */
	constexpr long double fmal(long double x, long double y, long double z) noexcept
	{
		return ccm::fma<long double>(x, y, z);
	}

	/**
	 * \}
	 */

} // namespace ccm

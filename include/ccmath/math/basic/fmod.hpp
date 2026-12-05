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

#include "ccmath/math/basic/__fmod/policy.hpp"

#include <type_traits>

namespace ccm
{

	/**
	 * \brief Returns the floating-point remainder of the division operation x/y.
	 * \note Some edge cases where NaN is returned are different from std::fmod due to the standard allowing implementation based returns.
	 * \tparam T A floating-point type.
	 * \param x A floating-point value.
	 * \param y A floating-point value.
	 * \return The floating-point remainder of the division operation x/y.
	 */
	template <typename Real, std::enable_if_t<std::is_floating_point_v<Real>, bool> = true>
	constexpr Real fmod(Real x, Real y)
	{
		return _internal::impl::fmod_impl_check(x, y);
	}

	/**
	 * \brief Returns the floating-point remainder of the division operation x/y.
	 * \tparam Integer An integral type.
	 * \param x An integral value.
	 * \param y An integral value.
	 * \return The floating-point remainder of the division operation x/y.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double fmod(Integer x, Integer y)
	{
		if (_internal::support::is_constant_evaluated())
		{
			return ccm::fmod(static_cast<double>(x), static_cast<double>(y));
		}

		return _internal::impl::fmod_impl_type_check(x, y);
	}

	/**
	 * \brief Returns the floating-point remainder of the division operation x/y.
	 * \tparam T A floating-point or integral type.
	 * \tparam U A floating-point or integral type.
	 * \param x A floating-point or integral value.
	 * \param y A floating-point or integral value.
	 * \return The floating-point remainder of the division operation x/y.
	 */
	template <typename T, typename U>
	constexpr auto fmod(T x, T y)
	{
		return _internal::impl::fmod_impl_type_check(x, y);
	}

	/**
	 * \brief Returns the floating-point remainder of the division operation x/y.
	 * \param x A floating-point value.
	 * \param y A floating-point value.
	 * \return The floating-point remainder of the division operation x/y.
	 */
	constexpr float fmodf(float x, float y)
	{
		return fmod<float>(x, y);
	}

	/**
	 * \brief Returns the floating-point remainder of the division operation x/y.
	 * \param x A floating-point value.
	 * \param y A floating-point value.
	 * \return The floating-point remainder of the division operation x/y.
	 */
	constexpr long double fmodl(long double x, long double y)
	{
		return fmod<long double>(x, y);
	}

} // namespace ccm

/// \ingroup basic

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
 * \file ccmath/math/basic/fmod.hpp
 * \ingroup basic
 * \brief Floating-point remainders with the quotient truncated toward zero.
 */

#pragma once

#include "ccmath/__internal/support/cmath_result.hpp"
#include "ccmath/math/basic/__fmod/policy.hpp"

#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup basic
	 * \{
	 */

	/**
	 * \brief Computes the remainder after truncating the quotient toward zero.
	 * \tparam Real Floating-point type of the arguments and result.
	 * \param x Dividend.
	 * \param y Divisor.
	 * \return The remainder with the sign of x or NaN for an infinite dividend or zero divisor.
	 */
	template <typename Real, std::enable_if_t<std::is_floating_point_v<Real>, bool> = true>
	constexpr Real fmod(Real x, Real y)
	{
		return _internal::impl::fmod_impl_check(x, y);
	}

	/**
	 * \brief Computes the truncating remainder after conversion to a common floating-point type.
	 * \tparam T Arithmetic type of x.
	 * \tparam U Arithmetic type of y.
	 * \param x Dividend.
	 * \param y Divisor.
	 * \return The remainder in the common floating-point type.
	 */
	template <typename T, typename U, _internal::support::enable_if_arithmetic_t<T, U> = true>
	constexpr auto fmod(T x, U y) -> _internal::support::cmath_result_t<T, U>
	{
		using shared_type = _internal::support::cmath_result_t<T, U>;
		return ccm::fmod<shared_type>(static_cast<shared_type>(x), static_cast<shared_type>(y));
	}

	/**
	 * \brief Single-precision form of ccm::fmod.
	 * \param x Dividend.
	 * \param y Divisor.
	 * \return The truncating remainder as a float.
	 */
	constexpr float fmodf(float x, float y)
	{
		return fmod<float>(x, y);
	}

	/**
	 * \brief Long double form of ccm::fmod.
	 * \param x Dividend.
	 * \param y Divisor.
	 * \return The truncating remainder as a long double.
	 */
	constexpr long double fmodl(long double x, long double y)
	{
		return fmod<long double>(x, y);
	}

	/**
	 * \}
	 */

} // namespace ccm

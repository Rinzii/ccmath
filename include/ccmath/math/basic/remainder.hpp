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
 * \file ccmath/math/basic/remainder.hpp
 * \ingroup basic
 * \brief Floating-point remainders with the quotient rounded to the nearest integer.
 */

#pragma once

#include "../../__internal/predef/attributes/always_inline.hpp"
#include "../../__internal/support/cmath_result.hpp"
#include "__fmod/fmod_impl.hpp"

#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup basic
	 * \{
	 */

	/**
	 * \brief Computes the remainder using the nearest integer quotient with ties to even.
	 * \tparam T Floating-point type of the arguments and result.
	 * \param x Dividend.
	 * \param y Divisor.
	 * \return The signed remainder or NaN for an infinite dividend or zero divisor.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	CCM_ALWAYS_INLINE constexpr T remainder(T x, T y)
	{
		return _internal::impl::remainder_kernel<true>(x, y);
	}

	/**
	 * \brief Computes the nearest-quotient remainder after conversion to a common floating-point type.
	 * \tparam T Arithmetic type of x.
	 * \tparam U Arithmetic type of y.
	 * \param x Dividend.
	 * \param y Divisor.
	 * \return The remainder in the common floating-point type.
	 */
	template <typename T, typename U>
	constexpr auto remainder(T x, U y) -> _internal::support::cmath_result_t<T, U>
	{
		using shared_type = _internal::support::cmath_result_t<T, U>;
		return ccm::remainder<shared_type>(_internal::support::cmath_promote<shared_type>(x), _internal::support::cmath_promote<shared_type>(y));
	}

	/**
	 * \brief Single-precision form of ccm::remainder.
	 * \param x Dividend.
	 * \param y Divisor.
	 * \return The nearest-quotient remainder as a float.
	 */
	constexpr float remainderf(float x, float y)
	{
		return ccm::remainder<float>(x, y);
	}

	/**
	 * \brief Long double form of ccm::remainder.
	 * \param x Dividend.
	 * \param y Divisor.
	 * \return The nearest-quotient remainder as a long double.
	 */
	constexpr long double remainderl(long double x, long double y)
	{
		return ccm::remainder<long double>(x, y);
	}

	/**
	 * \}
	 */

} // namespace ccm

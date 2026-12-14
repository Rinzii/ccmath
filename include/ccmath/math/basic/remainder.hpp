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

#include "ccmath/__internal/support/cmath_result.hpp"
#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/math/basic/__remainder/policy.hpp"
#include "ccmath/math/basic/__remquo/kernel.hpp"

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
	constexpr T remainder(T x, T y)
	{
		if (!_internal::support::is_constant_evaluated())
		{
			return _internal::rt::remainder_rt(x, y);
		}

		// remainder is the remainder component of remquo.
		int quotient = 0;
		return _internal::gen::remquo_gen<T>(x, y, &quotient);
	}

	/**
	 * \brief Computes the nearest-quotient remainder after conversion to a common floating-point type.
	 * \tparam T Arithmetic type of x.
	 * \tparam U Arithmetic type of y.
	 * \param x Dividend.
	 * \param y Divisor.
	 * \return The remainder in the common floating-point type.
	 */
	template <typename T, typename U, _internal::support::enable_if_arithmetic_t<T, U> = true>
	constexpr auto remainder(T x, U y) -> _internal::support::cmath_result_t<T, U>
	{
		using shared_type = _internal::support::cmath_result_t<T, U>;
		return ccm::remainder<shared_type>(static_cast<shared_type>(x), static_cast<shared_type>(y));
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

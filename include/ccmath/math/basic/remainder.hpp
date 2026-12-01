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

#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/math/basic/__remainder/policy.hpp"
#include "ccmath/math/basic/__remquo/kernel.hpp"

#include <type_traits>

namespace ccm
{

	/**
	 * \brief Returns the remainder of the division of x by y.
	 * \tparam T Type of the values to compare.
	 * \param x Dividend.
	 * \param y Divisor.
	 * \return The remainder of the division of x by y.
	 */
	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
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
	 * \brief Returns the remainder of the division of x by y.
	 * \tparam Integer Type of the values to compare.
	 * \param x Dividend.
	 * \param y Divisor.
	 * \return The remainder of the division of x by y as a double.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double remainder(Integer x, Integer y)
	{
		return ccm::remainder<double>(static_cast<double>(x), static_cast<double>(y));
	}

	/**
	 * \brief Returns the remainder of the division of x by y.
	 * \param x Dividend.
	 * \param y Divisor.
	 * \return The remainder of the division of x by y.
	 */
	constexpr float remainderf(float x, float y)
	{
		return ccm::remainder<float>(x, y);
	}

	/**
	 * \brief Returns the remainder of the division of x by y.
	 * \param x Dividend.
	 * \param y Divisor.
	 * \return The remainder of the division of x by y.
	 */
	constexpr long double remainderl(long double x, long double y)
	{
		return ccm::remainder<long double>(x, y);
	}

} // namespace ccm

/// \ingroup basic

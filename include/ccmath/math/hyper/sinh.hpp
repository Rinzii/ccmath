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
 * \file ccmath/math/hyper/sinh.hpp
 * \ingroup hyper
 * \brief Hyperbolic sine.
 */

#pragma once

#include "../../__internal/math/hyper/sinh_cosh.hpp"

#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup hyper
	 * \{
	 */

	/**
	 * \brief Computes the hyperbolic sine.
	 * \tparam T Floating-point type of the argument and result.
	 * \param x Any real number.
	 * \return The hyperbolic sine of x.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T sinh(T x) noexcept
	{
		return _internal::impl::sinh_cosh<false>(x);
	}

	/**
	 * \brief Computes the hyperbolic sine after converting the argument to double.
	 * \tparam Integer Integral type of the argument.
	 * \param x Any real number.
	 * \return The hyperbolic sine of x.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double sinh(Integer x) noexcept
	{
		return ccm::sinh(static_cast<double>(x));
	}

	/**
	 * \brief Single-precision form of ccm::sinh.
	 * \param x Any real number.
	 * \return The hyperbolic sine of x.
	 */
	constexpr float sinhf(float x) noexcept
	{
		return ccm::sinh(x);
	}

	/**
	 * \brief Long double form of ccm::sinh.
	 * \param x Any real number.
	 * \return The hyperbolic sine of x.
	 */
	constexpr long double sinhl(long double x) noexcept
	{
		return ccm::sinh(x);
	}

	/**
	 * \}
	 */
} // namespace ccm

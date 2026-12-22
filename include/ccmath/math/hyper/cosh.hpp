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
 * \file ccmath/math/hyper/cosh.hpp
 * \ingroup hyper
 * \brief Hyperbolic cosine.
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
	 * \brief Computes the hyperbolic cosine.
	 * \tparam T Floating-point type of the argument and result.
	 * \param x Any real number.
	 * \return The hyperbolic cosine of x, at least 1 for real inputs.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T cosh(T x) noexcept
	{
		return _internal::impl::sinh_cosh<true>(x);
	}

	/**
	 * \brief Computes the hyperbolic cosine after converting the argument to double.
	 * \tparam Integer Integral type of the argument.
	 * \param x Any real number.
	 * \return The hyperbolic cosine of x, at least 1 for real inputs.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double cosh(Integer x) noexcept
	{
		return ccm::cosh(static_cast<double>(x));
	}

	/**
	 * \brief Single-precision form of ccm::cosh.
	 * \param x Any real number.
	 * \return The hyperbolic cosine of x, at least 1 for real inputs.
	 */
	constexpr float coshf(float x) noexcept
	{
		return ccm::cosh(x);
	}

	/**
	 * \brief Long double form of ccm::cosh.
	 * \param x Any real number.
	 * \return The hyperbolic cosine of x, at least 1 for real inputs.
	 */
	constexpr long double coshl(long double x) noexcept
	{
		return ccm::cosh(x);
	}

	/**
	 * \}
	 */
} // namespace ccm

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

#include "../../__internal/config/abi.hpp"
#include "../../__internal/cpp/type_traits.hpp"
#include "../../__internal/math/hyper/sinh_cosh.hpp"

CCM_BEGIN_NAMESPACE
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
	template <typename T, _internal::cpp::enable_if_floating_point_t<T> = true>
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
	template <typename Integer, _internal::cpp::enable_if_integral_t<Integer> = true>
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
CCM_END_NAMESPACE

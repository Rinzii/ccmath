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

#include "../../__internal/config/abi.hpp"
#include "../../__internal/cpp/type_traits.hpp"
#include "../../__internal/math/hyper/sinh_cosh.hpp"

CCM_BEGIN_NAMESPACE
	/**
	 * \addtogroup hyper
	 * \{
	 */

	/**
	 * \brief Computes the hyperbolic cosine.
	 */
	template <typename T, _internal::cpp::enable_if_floating_point_t<T> = true>
	constexpr T cosh(T x) noexcept
	{
		return _internal::impl::sinh_cosh<true>(x);
	}

	/**
	 * \brief Computes the hyperbolic cosine after converting the argument to double.
	 */
	template <typename Integer, _internal::cpp::enable_if_integral_t<Integer> = true>
	constexpr double cosh(Integer x) noexcept
	{
		return ccm::cosh(static_cast<double>(x));
	}

	/**
	 * \brief Single-precision form of ccm::cosh.
	 */
	constexpr float coshf(float x) noexcept
	{
		return ccm::cosh(x);
	}

	/**
	 * \brief Long double form of ccm::cosh.
	 */
	constexpr long double coshl(long double x) noexcept
	{
		return ccm::cosh(x);
	}

	/**
	 * \}
	 */
CCM_END_NAMESPACE

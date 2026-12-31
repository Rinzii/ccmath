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
 * \file ccmath/math/trig/asin.hpp
 * \ingroup trig
 * \brief Inverse sine in radians.
 */

#pragma once

#include "../../__internal/config/abi.hpp"
#include "../../__internal/cpp/type_traits.hpp"
#include "../../__internal/math/trig/inv_trig_impl.hpp"
#include "../../__internal/predef/attributes/always_inline.hpp"
#include "../../__internal/support/fp/range_result.hpp"
#include "../../__internal/support/is_constant_evaluated.hpp"

CCM_BEGIN_NAMESPACE
	/**
	 * \addtogroup trig
	 * \{
	 */

	/**
	 * \brief Computes the principal inverse sine.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Sine in the interval [-1, 1].
	 * \return An angle in [-π/2, π/2] radians, or NaN for a value outside the domain.
	 */
	template <typename T, _internal::cpp::enable_if_non_integral_t<T> = true>
	CCM_ALWAYS_INLINE constexpr T asin(T num)
	{
		if (_internal::support::is_constant_evaluated() && _internal::support::fp::constant_inexact_subnormal(num))
		{
			return num;
		}

		return _internal::impl::asin_impl(num);
	}

	/**
	 * \brief Computes the inverse sine after converting the argument to double.
	 * \tparam Integer Integral type of the argument.
	 * \param num Integer in the interval [-1, 1].
	 * \return The principal angle in radians as a double.
	 */
	template <typename Integer, _internal::cpp::enable_if_integral_t<Integer> = true>
	constexpr double asin(Integer num)
	{
		return ccm::asin<double>(static_cast<double>(num));
	}

	/**
	 * \brief Single-precision form of ccm::asin.
	 * \param num Sine in the interval [-1, 1].
	 * \return The principal angle in radians as a float.
	 */
	constexpr float asinf(float num)
	{
		return ccm::asin<float>(num);
	}

	/**
	 * \brief Long double form of ccm::asin.
	 * \param num Sine in the interval [-1, 1].
	 * \return The principal angle in radians as a long double.
	 */
	constexpr long double asinl(long double num)
	{
		return ccm::asin<long double>(num);
	}

	/**
	 * \}
	 */

CCM_END_NAMESPACE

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
 * \file ccmath/math/trig/sin.hpp
 * \ingroup trig
 * \brief Sine of an angle in radians.
 */

#pragma once

#include "../../__internal/config/abi.hpp"
#include "../../__internal/cpp/type_traits.hpp"
#include "../../__internal/predef/attributes/always_inline.hpp"
#include "../../__internal/support/fp/range_result.hpp"
#include "../../__internal/support/is_constant_evaluated.hpp"
#include "__sin/kernel.hpp"

CCM_BEGIN_NAMESPACE
	/**
	 * \addtogroup trig
	 * \{
	 */

	/**
	 * \brief Computes the sine of an angle.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Angle in radians.
	 * \return The sine in [-1, 1], or NaN for an infinite angle.
	 */
	template <typename T, _internal::cpp::enable_if_non_integral_t<T> = true>
	CCM_ALWAYS_INLINE constexpr T sin(T num)
	{
		if (_internal::support::is_constant_evaluated() && _internal::support::fp::constant_inexact_subnormal(num))
		{
			return num;
		}

		return _internal::gen::sin_gen(num);
	}

	/**
	 * \brief Computes the sine after converting the argument to double.
	 * \tparam Integer Integral type of the argument.
	 * \param num Angle in radians.
	 * \return The sine as a double.
	 */
	template <typename Integer, _internal::cpp::enable_if_integral_t<Integer> = true>
	constexpr double sin(Integer num)
	{
		return ccm::sin<double>(static_cast<double>(num));
	}

	/**
	 * \brief Single-precision form of ccm::sin.
	 * \param num Angle in radians.
	 * \return The sine as a float.
	 */
	constexpr float sinf(float num)
	{
		return ccm::sin<float>(num);
	}

	/**
	 * \brief Long double form of ccm::sin.
	 * \param num Angle in radians.
	 * \return The sine as a long double.
	 */
	constexpr long double sinl(long double num)
	{
		return ccm::sin<long double>(num);
	}

	/**
	 * \}
	 */

CCM_END_NAMESPACE

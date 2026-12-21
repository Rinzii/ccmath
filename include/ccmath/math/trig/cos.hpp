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
 * \file ccmath/math/trig/cos.hpp
 * \ingroup trig
 * \brief Cosine of an angle in radians.
 */

#pragma once

#include "../../__internal/predef/attributes/always_inline.hpp"
#include "__cos/kernel.hpp"

#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup trig
	 * \{
	 */

	/**
	 * \brief Computes the cosine of an angle.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Angle in radians.
	 * \return The cosine in [-1, 1], or NaN for an infinite angle.
	 */
	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
	CCM_ALWAYS_INLINE constexpr T cos(T num)
	{
		return _internal::gen::cos_gen(num);
	}

	/**
	 * \brief Computes the cosine after converting the argument to double.
	 * \tparam Integer Integral type of the argument.
	 * \param num Angle in radians.
	 * \return The cosine as a double.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double cos(Integer num)
	{
		return ccm::cos<double>(static_cast<double>(num));
	}

	/**
	 * \brief Single-precision form of ccm::cos.
	 * \param num Angle in radians.
	 * \return The cosine as a float.
	 */
	constexpr float cosf(float num)
	{
		return ccm::cos<float>(num);
	}

	/**
	 * \brief Long double form of ccm::cos.
	 * \param num Angle in radians.
	 * \return The cosine as a long double.
	 */
	constexpr long double cosl(long double num)
	{
		return ccm::cos<long double>(num);
	}

	/**
	 * \}
	 */

} // namespace ccm

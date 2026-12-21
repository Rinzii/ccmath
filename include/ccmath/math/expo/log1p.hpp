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
 * \file ccmath/math/expo/log1p.hpp
 * \ingroup expo
 * \brief Natural logarithms of one plus the argument.
 */

#pragma once

#include "__log1p/kernel.hpp"

#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup expo
	 * \{
	 */

	/**
	 * \brief Computes the natural logarithm of one plus the argument accurately near zero.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Increment to one.
	 * \return The natural logarithm of 1 + num. An argument of -1 gives negative infinity and smaller values give NaN.
	 */
	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
	constexpr T log1p(T num)
	{
		return _internal::gen::log1p_gen(num);
	}

	/**
	 * \brief Computes the logarithm of one plus an integer converted to double.
	 * \tparam Integer Integer type of the argument.
	 * \param num Integer increment to one.
	 * \return The natural logarithm of 1 + num as a double.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double log1p(Integer num)
	{
		return ccm::log1p<double>(static_cast<double>(num));
	}

	/**
	 * \brief Single-precision form of ccm::log1p.
	 * \param num Increment to one.
	 * \return The natural logarithm of 1 + num as a float.
	 */
	constexpr float log1pf(float num)
	{
		return ccm::log1p<float>(num);
	}

	/**
	 * \brief Long double form of ccm::log1p.
	 * \param num Increment to one.
	 * \return The natural logarithm of 1 + num as a long double.
	 */
	constexpr long double log1pl(long double num)
	{
		return ccm::log1p<long double>(num);
	}

	/**
	 * \}
	 */

} // namespace ccm

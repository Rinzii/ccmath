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
 * \file ccmath/math/expo/log10.hpp
 * \ingroup expo
 * \brief Decimal logarithms.
 */

#pragma once

#include "__log10/kernel.hpp"

#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup expo
	 * \{
	 */

	/**
	 * \brief Computes the base-10 logarithm.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Argument of the logarithm.
	 * \return The base-10 logarithm of num. Negative arguments give NaN and either signed zero gives negative infinity.
	 */
	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
	constexpr T log10(T num)
	{
		return _internal::gen::log10_gen(num);
	}

	/**
	 * \brief Computes the base-10 logarithm after converting an integer to double.
	 * \tparam Integer Integer type of the argument.
	 * \param num Integer argument of the logarithm.
	 * \return The base-10 logarithm of num as a double.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double log10(Integer num)
	{
		return ccm::log10<double>(static_cast<double>(num));
	}

	/**
	 * \brief Single-precision form of ccm::log10.
	 * \param num Argument of the logarithm.
	 * \return The base-10 logarithm of num as a float.
	 */
	constexpr float log10f(float num)
	{
		return ccm::log10<float>(num);
	}

	/**
	 * \brief Long double form of ccm::log10.
	 * \param num Argument of the logarithm.
	 * \return The base-10 logarithm of num as a long double.
	 */
	constexpr long double log10l(long double num)
	{
		return ccm::log10<long double>(num);
	}

	/**
	 * \}
	 */

} // namespace ccm

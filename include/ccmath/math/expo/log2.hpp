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
 * \file ccmath/math/expo/log2.hpp
 * \ingroup expo
 * \brief Binary logarithms.
 */

#pragma once

#include "__log2/kernel.hpp"

#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup expo
	 * \{
	 */

	/**
	 * \brief Computes the base-2 logarithm.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Argument of the logarithm.
	 * \return The base-2 logarithm of num. Negative arguments give NaN and either signed zero gives negative infinity.
	 */
	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
	constexpr T log2(T num) noexcept
	{
		return _internal::gen::log2_gen(num);
	}

	/**
	 * \brief Computes the base-2 logarithm after converting an integer to double.
	 * \tparam Integer Integer type of the argument.
	 * \param num Integer argument of the logarithm.
	 * \return The base-2 logarithm of num as a double.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double log2(Integer num) noexcept
	{
		return ccm::log2<double>(static_cast<double>(num));
	}

	/**
	 * \brief Single-precision form of ccm::log2.
	 * \param num Argument of the logarithm.
	 * \return The base-2 logarithm of num as a float.
	 */
	constexpr float log2f(float num)
	{
		return ccm::log2<float>(num);
	}

	/**
	 * \brief Long double form of ccm::log2.
	 * \param num Argument of the logarithm.
	 * \return The base-2 logarithm of num as a long double.
	 */
	constexpr long double log2l(long double num)
	{
		return ccm::log2<long double>(num);
	}

	/**
	 * \}
	 */

} // namespace ccm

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
 * \file ccmath/math/expo/log.hpp
 * \ingroup expo
 * \brief Natural logarithms.
 */

#pragma once

#include "__log/kernel.hpp"

#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup expo
	 * \{
	 */

	/**
	 * \brief Computes the natural logarithm.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Argument of the logarithm.
	 * \return The natural logarithm of num. Negative arguments give NaN and either signed zero gives negative infinity.
	 */
	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
	constexpr T log(const T num) noexcept
	{
		return _internal::gen::log_gen(num);
	}

	/**
	 * \brief Computes the natural logarithm after converting an integer to double.
	 * \tparam Integer Integer type of the argument.
	 * \param num Integer argument of the logarithm.
	 * \return The natural logarithm of num as a double.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double log(const Integer num) noexcept
	{
		return ccm::log<double>(static_cast<double>(num));
	}

	/**
	 * \brief Single-precision form of ccm::log.
	 * \param num Argument of the logarithm.
	 * \return The natural logarithm of num as a float.
	 */
	constexpr float logf(const float num) noexcept
	{
		return ccm::log<float>(num);
	}

	/**
	 * \brief Long double form of ccm::log.
	 * \param num Argument of the logarithm.
	 * \return The natural logarithm of num as a long double.
	 */
	constexpr long double logl(long double num) noexcept
	{
		return ccm::log<long double>(num);
	}

	/**
	 * \}
	 */

} // namespace ccm

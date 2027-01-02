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

#include "../../__internal/config/abi.hpp"
#include "../../__internal/cpp/type_traits.hpp"
#include "__log/kernel.hpp"

CCM_BEGIN_NAMESPACE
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
	template <typename T, _internal::cpp::enable_if_non_integral_t<T> = true>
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
	template <typename Integer, _internal::cpp::enable_if_integral_t<Integer> = true>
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

CCM_END_NAMESPACE

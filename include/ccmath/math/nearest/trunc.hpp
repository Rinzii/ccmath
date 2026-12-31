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
 * \file ccmath/math/nearest/trunc.hpp
 * \ingroup nearest
 * \brief Rounding toward zero.
 */

#pragma once

#include "../../__internal/config/abi.hpp"
#include "../../__internal/cpp/type_traits.hpp"
#include "../../__internal/math/nearest/integral_round.hpp"

CCM_BEGIN_NAMESPACE
	/**
	 * \addtogroup nearest
	 * \{
	 */

	/**
	 * \brief Discards the fractional part of a value.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Value to truncate.
	 * \return The integer part of num in floating-point format, with its sign preserved.
	 */
	template <typename T, _internal::cpp::enable_if_non_integral_t<T> = true>
	constexpr T trunc(T num) noexcept
	{
		return _internal::rt::fixed_round<_internal::support::fp::rounding_mode::eTowardZero>(num);
	}

	/**
	 * \brief Converts an integer to double.
	 * \tparam Integer Integral type of the argument.
	 * \param num Integer value.
	 * \return The value of num as a double.
	 */
	template <typename Integer, _internal::cpp::enable_if_integral_t<Integer> = true>
	constexpr double trunc(Integer num) noexcept
	{
		return static_cast<double>(num);
	}

	/**
	 * \brief Single-precision form of ccm::trunc.
	 * \param num Value to truncate.
	 * \return The truncated value as a float.
	 */
	constexpr float truncf(float num) noexcept
	{
		return ccm::trunc<float>(num);
	}

	/**
	 * \brief Long double form of ccm::trunc.
	 * \param num Value to truncate.
	 * \return The truncated value as a long double.
	 */
	constexpr long double truncl(long double num) noexcept
	{
		return ccm::trunc<long double>(num);
	}

	/**
	 * \}
	 */

CCM_END_NAMESPACE

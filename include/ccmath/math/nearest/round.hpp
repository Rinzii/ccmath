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
 * \file ccmath/math/nearest/round.hpp
 * \ingroup nearest
 * \brief Rounding to the nearest integer with ties away from zero.
 */

#pragma once

#include "../../__internal/math/nearest/integral_round.hpp"

#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup nearest
	 * \{
	 */

	/**
	 * \brief Rounds to the nearest integer regardless of the current rounding mode.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Value to round.
	 * \return The nearest integer in floating-point format, with halfway cases rounded away from zero.
	 */
	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
	constexpr T round(T num) noexcept
	{
		return _internal::rt::fixed_round<_internal::support::fp::rounding_mode::eToNearestFromZero>(num);
	}

	/**
	 * \brief Converts an integer to double.
	 * \tparam Integer Integral type of the argument.
	 * \param num Integer value.
	 * \return The value of num as a double.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double round(Integer num) noexcept
	{
		return static_cast<double>(num);
	}

	/**
	 * \brief Single-precision form of ccm::round.
	 * \param num Value to round.
	 * \return The nearest integer as a float.
	 */
	constexpr float roundf(float num) noexcept
	{
		return ccm::round<float>(num);
	}

	/**
	 * \brief Long double form of ccm::round.
	 * \param num Value to round.
	 * \return The nearest integer as a long double.
	 */
	constexpr long double roundl(long double num) noexcept
	{
		return ccm::round<long double>(num);
	}

	/**
	 * \}
	 */

} // namespace ccm

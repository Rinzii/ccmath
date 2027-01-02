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
 * \file ccmath/math/nearest/floor.hpp
 * \ingroup nearest
 * \brief Rounding toward negative infinity.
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
	 * \brief Rounds toward negative infinity.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Value to round.
	 * \return The greatest integer less than or equal to num, in floating-point format.
	 */
	template <typename T, _internal::cpp::enable_if_non_integral_t<T> = true>
	constexpr T floor(T num) noexcept
	{
		return _internal::rt::fixed_round<_internal::support::fp::rounding_mode::eDownward>(num);
	}

	/**
	 * \brief Converts an integer to double.
	 * \tparam Integer Integral type of the argument.
	 * \param num Integer value.
	 * \return The value of num as a double.
	 */
	template <typename Integer, _internal::cpp::enable_if_integral_t<Integer> = true>
	constexpr double floor(Integer num) noexcept
	{
		return static_cast<double>(num); // All integers already have a floor value. Just cast to double and return.
	}

	/**
	 * \brief Single-precision form of ccm::floor.
	 * \param num Value to round.
	 * \return The floor as a float.
	 */
	constexpr float floorf(float num) noexcept
	{
		return ccm::floor<float>(num);
	}

	/**
	 * \brief Long double form of ccm::floor.
	 * \param num Value to round.
	 * \return The floor as a long double.
	 */
	constexpr long double floorl(long double num) noexcept
	{
		return ccm::floor<long double>(num);
	}

	/**
	 * \}
	 */

CCM_END_NAMESPACE

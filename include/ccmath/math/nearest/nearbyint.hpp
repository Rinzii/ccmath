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
 * \file ccmath/math/nearest/nearbyint.hpp
 * \ingroup nearest
 * \brief Rounding in the current mode without raising FE_INEXACT.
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
	 * \brief Rounds to an integer in the current rounding mode without raising FE_INEXACT.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Value to round.
	 * \return The rounded value in floating-point format.
	 */
	template <class T, _internal::cpp::enable_if_floating_point_t<T> = true>
	constexpr T nearbyint(T num) noexcept
	{
		return _internal::rt::current_round<false>(num);
	}

	/**
	 * \brief Converts an integer to double.
	 * \tparam Integer Integral type of the argument.
	 * \param num Integer value.
	 * \return The value of num as a double.
	 */
	template <class Integer, _internal::cpp::enable_if_integral_t<Integer> = true>
	constexpr double nearbyint(Integer num) noexcept
	{
		return static_cast<double>(num);
	}

	/**
	 * \brief Single-precision form of ccm::nearbyint.
	 * \param num Value to round.
	 * \return The rounded value as a float.
	 */
	constexpr float nearbyintf(float num) noexcept
	{
		return ccm::nearbyint(num);
	}

	/**
	 * \brief Long double form of ccm::nearbyint.
	 * \param num Value to round.
	 * \return The rounded value as a long double.
	 */
	constexpr long double nearbyintl(long double num) noexcept
	{
		return ccm::nearbyint(num);
	}

	/**
	 * \}
	 */

CCM_END_NAMESPACE

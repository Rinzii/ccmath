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

#include "../../__internal/config/abi.hpp"
#include "../../__internal/cpp/type_traits.hpp"
#include "../../__internal/math/nearest/integral_round.hpp"

CCM_BEGIN_NAMESPACE
	/**
	 * \addtogroup nearest
	 * \{
	 */

	/**
	 * \brief Rounds to the nearest integer regardless of the current rounding mode.
	 */
	template <typename T, _internal::cpp::enable_if_non_integral_t<T> = true>
	constexpr T round(T num) noexcept
	{
		return _internal::rt::fixed_round<_internal::support::fp::rounding_mode::eToNearestFromZero>(num);
	}

	/**
	 * \brief Converts an integer to double.
	 */
	template <typename Integer, _internal::cpp::enable_if_integral_t<Integer> = true>
	constexpr double round(Integer num) noexcept
	{
		return static_cast<double>(num);
	}

	/**
	 * \brief Single-precision form of ccm::round.
	 */
	constexpr float roundf(float num) noexcept
	{
		return ccm::round<float>(num);
	}

	/**
	 * \brief Long double form of ccm::round.
	 */
	constexpr long double roundl(long double num) noexcept
	{
		return ccm::round<long double>(num);
	}

	/**
	 * \}
	 */

CCM_END_NAMESPACE

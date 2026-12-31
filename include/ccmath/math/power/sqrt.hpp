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
 * \file ccmath/math/power/sqrt.hpp
 * \ingroup power
 * \brief Principal square roots of floating-point numbers and integers.
 */

#pragma once

#include "../../__internal/config/abi.hpp"
#include "../../__internal/cpp/type_traits.hpp"
#include "__sqrt/policy.hpp"

CCM_BEGIN_NAMESPACE
	/**
	 * \addtogroup power
	 * \{
	 */

	/**
	 * \brief Computes the principal square root of a floating-point value.
	 */
	template <typename T, _internal::cpp::enable_if_floating_point_t<T> = true>
	constexpr T sqrt(T num)
	{
		return _internal::sqrt_impl(num);
	}

	/**
	 * \brief Computes a square root after conversion to double.
	 */
	template <typename Integer, _internal::cpp::enable_if_non_floating_point_t<Integer> = true>
	constexpr double sqrt(Integer num)
	{
		return ccm::sqrt<double>(static_cast<double>(num));
	}

	/**
	 * \brief Single-precision form of ccm::sqrt.
	 */
	constexpr float sqrtf(float num)
	{
		return ccm::sqrt<float>(num);
	}

	/**
	 * \brief Long double form of ccm::sqrt.
	 */
	constexpr long double sqrtl(long double num)
	{
		return ccm::sqrt<long double>(num);
	}

	/**
	 * \}
	 */

CCM_END_NAMESPACE

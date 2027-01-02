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

#include "../../__internal/config/abi.hpp"
#include "../../__internal/cpp/type_traits.hpp"
#include "__log2/kernel.hpp"

CCM_BEGIN_NAMESPACE
	/**
	 * \addtogroup expo
	 * \{
	 */

	/**
	 * \brief Computes the base-2 logarithm.
	 */
	template <typename T, _internal::cpp::enable_if_non_integral_t<T> = true>
	constexpr T log2(T num) noexcept
	{
		return _internal::gen::log2_gen(num);
	}

	/**
	 * \brief Computes the base-2 logarithm after converting an integer to double.
	 */
	template <typename Integer, _internal::cpp::enable_if_integral_t<Integer> = true>
	constexpr double log2(Integer num) noexcept
	{
		return ccm::log2<double>(static_cast<double>(num));
	}

	/**
	 * \brief Single-precision form of ccm::log2.
	 */
	constexpr float log2f(float num)
	{
		return ccm::log2<float>(num);
	}

	/**
	 * \brief Long double form of ccm::log2.
	 */
	constexpr long double log2l(long double num)
	{
		return ccm::log2<long double>(num);
	}

	/**
	 * \}
	 */

CCM_END_NAMESPACE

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
 * \file ccmath/math/trig/tan.hpp
 * \ingroup trig
 * \brief Tangent of an angle in radians.
 */

#pragma once

#include "../../__internal/config/abi.hpp"
#include "../../__internal/cpp/type_traits.hpp"
#include "__tan/kernel.hpp"

CCM_BEGIN_NAMESPACE
	/**
	 * \addtogroup trig
	 * \{
	 */

	/**
	 * \brief Computes the tangent of an angle.
	 */
	template <typename T, _internal::cpp::enable_if_non_integral_t<T> = true>
	constexpr T tan(T num)
	{
		return _internal::gen::tan_gen(num);
	}

	/**
	 * \brief Computes the tangent after converting the argument to double.
	 */
	template <typename Integer, _internal::cpp::enable_if_integral_t<Integer> = true>
	constexpr double tan(Integer num)
	{
		return ccm::tan<double>(static_cast<double>(num));
	}

	/**
	 * \brief Single-precision form of ccm::tan.
	 */
	constexpr float tanf(float num)
	{
		return ccm::tan<float>(num);
	}

	/**
	 * \brief Long double form of ccm::tan.
	 */
	constexpr long double tanl(long double num)
	{
		return ccm::tan<long double>(num);
	}

	/**
	 * \}
	 */

CCM_END_NAMESPACE

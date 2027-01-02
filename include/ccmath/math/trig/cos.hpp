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
 * \file ccmath/math/trig/cos.hpp
 * \ingroup trig
 * \brief Cosine of an angle in radians.
 */

#pragma once

#include "../../__internal/config/abi.hpp"
#include "../../__internal/cpp/type_traits.hpp"
#include "../../__internal/predef/attributes/always_inline.hpp"
#include "__cos/kernel.hpp"

CCM_BEGIN_NAMESPACE
	/**
	 * \addtogroup trig
	 * \{
	 */

	/**
	 * \brief Computes the cosine of an angle.
	 */
	template <typename T, _internal::cpp::enable_if_non_integral_t<T> = true>
	CCM_ALWAYS_INLINE constexpr T cos(T num)
	{
		return _internal::gen::cos_gen(num);
	}

	/**
	 * \brief Computes the cosine after converting the argument to double.
	 */
	template <typename Integer, _internal::cpp::enable_if_integral_t<Integer> = true>
	constexpr double cos(Integer num)
	{
		return ccm::cos<double>(static_cast<double>(num));
	}

	/**
	 * \brief Single-precision form of ccm::cos.
	 */
	constexpr float cosf(float num)
	{
		return ccm::cos<float>(num);
	}

	/**
	 * \brief Long double form of ccm::cos.
	 */
	constexpr long double cosl(long double num)
	{
		return ccm::cos<long double>(num);
	}

	/**
	 * \}
	 */

CCM_END_NAMESPACE

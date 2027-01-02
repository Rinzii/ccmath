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
 * \file ccmath/math/trig/acos.hpp
 * \ingroup trig
 * \brief Inverse cosine in radians.
 */

#pragma once

#include "../../__internal/config/abi.hpp"
#include "../../__internal/cpp/type_traits.hpp"
#include "../../__internal/math/trig/inv_trig_impl.hpp"
#include "../../__internal/predef/attributes/always_inline.hpp"

CCM_BEGIN_NAMESPACE
	/**
	 * \addtogroup trig
	 * \{
	 */

	/**
	 * \brief Computes the principal inverse cosine.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Cosine in the interval [-1, 1].
	 * \return An angle in [0, π] radians, or NaN for a value outside the domain.
	 */
	template <typename T, _internal::cpp::enable_if_non_integral_t<T> = true>
	CCM_ALWAYS_INLINE constexpr T acos(T num)
	{
		return _internal::impl::acos_impl(num);
	}

	/**
	 * \brief Computes the inverse cosine after converting the argument to double.
	 * \tparam Integer Integral type of the argument.
	 * \param num Integer in the interval [-1, 1].
	 * \return The principal angle in radians as a double.
	 */
	template <typename Integer, _internal::cpp::enable_if_integral_t<Integer> = true>
	constexpr double acos(Integer num)
	{
		return ccm::acos<double>(static_cast<double>(num));
	}

	/**
	 * \brief Single-precision form of ccm::acos.
	 * \param num Cosine in the interval [-1, 1].
	 * \return The principal angle in radians as a float.
	 */
	constexpr float acosf(float num)
	{
		return ccm::acos<float>(num);
	}

	/**
	 * \brief Long double form of ccm::acos.
	 * \param num Cosine in the interval [-1, 1].
	 * \return The principal angle in radians as a long double.
	 */
	constexpr long double acosl(long double num)
	{
		return ccm::acos<long double>(num);
	}

	/**
	 * \}
	 */

CCM_END_NAMESPACE

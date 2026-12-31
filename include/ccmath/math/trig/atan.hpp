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
 * \file ccmath/math/trig/atan.hpp
 * \ingroup trig
 * \brief Inverse tangent in radians.
 */

#pragma once

#include "../../__internal/config/abi.hpp"
#include "../../__internal/cpp/type_traits.hpp"
#include "../../__internal/math/trig/atan_impl.hpp"
#include "../../__internal/predef/attributes/always_inline.hpp"

CCM_BEGIN_NAMESPACE
	/**
	 * \addtogroup trig
	 * \{
	 */

	/**
	 * \brief Computes the principal inverse tangent.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Tangent of the angle.
	 * \return An angle in [-π/2, π/2] radians.
	 */
	template <typename T, _internal::cpp::enable_if_non_integral_t<T> = true>
	CCM_ALWAYS_INLINE constexpr T atan(T num)
	{
		return _internal::impl::atan_impl(num);
	}

	/**
	 * \brief Computes the inverse tangent after converting the argument to double.
	 * \tparam Integer Integral type of the argument.
	 * \param num Tangent of the angle.
	 * \return The principal angle in radians as a double.
	 */
	template <typename Integer, _internal::cpp::enable_if_integral_t<Integer> = true>
	constexpr double atan(Integer num)
	{
		return ccm::atan<double>(static_cast<double>(num));
	}

	/**
	 * \brief Single-precision form of ccm::atan.
	 * \param num Tangent of the angle.
	 * \return The principal angle in radians as a float.
	 */
	constexpr float atanf(float num)
	{
		return ccm::atan<float>(num);
	}

	/**
	 * \brief Long double form of ccm::atan.
	 * \param num Tangent of the angle.
	 * \return The principal angle in radians as a long double.
	 */
	constexpr long double atanl(long double num)
	{
		return ccm::atan<long double>(num);
	}

	/**
	 * \}
	 */

CCM_END_NAMESPACE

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

#include "__tan/kernel.hpp"

#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup trig
	 * \{
	 */

	/**
	 * \brief Computes the tangent of an angle.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Angle in radians.
	 * \return The tangent of num, or NaN for an infinite angle.
	 */
	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
	constexpr T tan(T num)
	{
		return _internal::gen::tan_gen(num);
	}

	/**
	 * \brief Computes the tangent after converting the argument to double.
	 * \tparam Integer Integral type of the argument.
	 * \param num Angle in radians.
	 * \return The tangent as a double.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double tan(Integer num)
	{
		return ccm::tan<double>(static_cast<double>(num));
	}

	/**
	 * \brief Single-precision form of ccm::tan.
	 * \param num Angle in radians.
	 * \return The tangent as a float.
	 */
	constexpr float tanf(float num)
	{
		return ccm::tan<float>(num);
	}

	/**
	 * \brief Long double form of ccm::tan.
	 * \param num Angle in radians.
	 * \return The tangent as a long double.
	 */
	constexpr long double tanl(long double num)
	{
		return ccm::tan<long double>(num);
	}

	/**
	 * \}
	 */

} // namespace ccm

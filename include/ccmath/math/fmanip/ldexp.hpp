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
 * \file ccmath/math/fmanip/ldexp.hpp
 * \ingroup fmanip
 * \brief Scaling by a power of two.
 */

// Resharper gets confused and thinks there is an unreachable code
// ReSharper disable CppDFAUnreachableFunctionCall

#pragma once

#include "../../__internal/config/abi.hpp"
#include "../../__internal/cpp/type_traits.hpp"
#include "../../__internal/math/fmanip/ldexp_impl.hpp"

CCM_BEGIN_NAMESPACE
	/**
	 * \addtogroup fmanip
	 * \{
	 */

	/**
	 * \brief Scales a floating-point value by a power of two.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Value to scale.
	 * \param exp Power of two to scale by.
	 * \return The product of num and two raised to exp.
	 */
	template <typename T, _internal::cpp::enable_if_non_integral_t<T> = true>
	constexpr T ldexp(T num, int exp)
	{
		return _internal::impl::ldexp_impl(num, exp);
	}

	/**
	 * \brief Scales an integer by a power of two after converting it to double.
	 * \tparam Integer Integer type of the input.
	 * \param num Integer to convert to double before scaling.
	 * \param exp Power of two to scale by.
	 * \return The product of the converted value and two raised to exp as a double.
	 */
	template <typename Integer, _internal::cpp::enable_if_integral_t<Integer> = true>
	constexpr double ldexp(Integer num, int exp)
	{
		return ccm::ldexp<double>(static_cast<double>(num), exp);
	}

	/**
	 * \brief Single-precision form of ccm::ldexp.
	 * \param num Value to scale.
	 * \param exp Power of two to scale by.
	 * \return The product of num and two raised to exp as a float.
	 */
	constexpr float ldexpf(float num, int exp) noexcept
	{
		return ccm::ldexp<float>(num, exp);
	}

	/**
	 * \brief Long double form of ccm::ldexp.
	 * \param num Value to scale.
	 * \param exp Power of two to scale by.
	 * \return The product of num and two raised to exp as a long double.
	 */
	constexpr long double ldexpl(long double num, int exp) noexcept
	{
		return ccm::ldexp<long double>(num, exp);
	}

	/**
	 * \}
	 */

CCM_END_NAMESPACE

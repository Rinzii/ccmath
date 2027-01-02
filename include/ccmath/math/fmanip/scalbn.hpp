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
 * \file ccmath/math/fmanip/scalbn.hpp
 * \ingroup fmanip
 * \brief Scaling by a power of the floating-point radix.
 */

#pragma once

#include "../../__internal/config/abi.hpp"
#include "../../__internal/cpp/type_traits.hpp"
#include "../../__internal/math/fmanip/ldexp_impl.hpp"
#include "../../__internal/support/cmath_result.hpp"
#include "ldexp.hpp"

#include <climits>

CCM_BEGIN_NAMESPACE
	/**
	 * \addtogroup fmanip
	 * \{
	 */

	/**
	 * \brief Scales a floating-point value by a power of the radix with an int exponent.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Value to scale.
	 * \param exp Power of the radix to scale by.
	 * \return The product of num and the floating-point radix raised to exp.
	 */
	template <typename T, _internal::cpp::enable_if_non_integral_t<T> = true>
	constexpr T scalbn(T num, int exp) noexcept
	{
		// All supported floating-point formats have radix two.
		return ccm::ldexp(num, exp);
	}

	/**
	 * \brief Scales a floating-point value by a power of the radix with a long exponent.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Value to scale.
	 * \param exp Power of the radix to scale by.
	 * \return The product of num and the floating-point radix raised to exp.
	 */
	template <typename T, _internal::cpp::enable_if_non_integral_t<T> = true>
	constexpr T scalbn(T num, long exp) noexcept
	{
		// Clamping before narrowing is safe because even the largest supported exponent difference fits in int.
		const long bounded_exp = exp < INT_MIN ? INT_MIN : exp > INT_MAX ? INT_MAX : exp;
		return ccm::ldexp(num, static_cast<int>(bounded_exp));
	}

	/**
	 * \brief Converts an integer to double and scales it with an int exponent.
	 * \tparam Integer Integer type of the input.
	 * \param num Integer to convert to double before scaling.
	 * \param exp Power of the radix to scale by.
	 * \return The product of the converted value and the floating-point radix raised to exp as a double.
	 */
	template <typename Integer, _internal::cpp::enable_if_integral_t<Integer> = true>
	constexpr double scalbn(Integer num, int exp) noexcept
	{
		return ccm::scalbn<double>(static_cast<double>(num), exp);
	}

	/**
	 * \brief Converts an integer to double and scales it with a long exponent.
	 * \tparam Integer Integer type of the input.
	 * \param num Integer to convert to double before scaling.
	 * \param exp Power of the radix to scale by.
	 * \return The product of the converted value and the floating-point radix raised to exp as a double.
	 */
	template <typename Integer, _internal::cpp::enable_if_integral_t<Integer> = true>
	constexpr double scalbn(Integer num, long exp) noexcept
	{
		return ccm::scalbn<double>(static_cast<double>(num), exp);
	}

	template <typename T,
			  typename Integer,
			  typename = _internal::cpp::enable_if_t<_internal::cpp::is_arithmetic_v<T> && _internal::cpp::is_integral_v<Integer>>>
	constexpr _internal::support::cmath_promote_t<T> scalbn(T num, Integer exp) noexcept
	{
		using result_type = _internal::support::cmath_promote_t<T>;
		return _internal::impl::ldexp_impl(static_cast<result_type>(num), +exp);
	}

	/**
	 * \brief Scales a floating-point value by a power of the radix using a long exponent.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Value to scale.
	 * \param exp Power of the radix to scale by.
	 * \return The product of num and the floating-point radix raised to exp.
	 */
	template <typename T, _internal::cpp::enable_if_non_integral_t<T> = true>
	constexpr T scalbln(T num, long int exp) noexcept
	{
		return ccm::scalbn(num, exp);
	}

	/**
	 * \brief Converts an integer to double and scales it using a long exponent.
	 * \tparam Integer Integer type of the input.
	 * \param num Integer to convert to double before scaling.
	 * \param exp Power of the radix to scale by.
	 * \return The product of the converted value and the floating-point radix raised to exp as a double.
	 */
	template <typename Integer, _internal::cpp::enable_if_integral_t<Integer> = true>
	constexpr double scalbln(Integer num, long int exp) noexcept
	{
		return ccm::scalbn<double>(static_cast<double>(num), exp);
	}

	/**
	 * \brief Single-precision form of ccm::scalbn with an int exponent.
	 * \param num Value to scale.
	 * \param exp Power of the radix to scale by.
	 * \return The product of num and the floating-point radix raised to exp as a float.
	 */
	constexpr float scalbnf(float num, int exp) noexcept
	{
		return ccm::scalbn<float>(num, exp);
	}

	/**
	 * \brief Single-precision form of ccm::scalbn with a long exponent.
	 * \param num Value to scale.
	 * \param exp Power of the radix to scale by.
	 * \return The product of num and the floating-point radix raised to exp as a float.
	 */
	constexpr float scalbnf(float num, long exp) noexcept
	{
		return ccm::scalbn<float>(num, exp);
	}

	template <typename Integer, _internal::cpp::enable_if_integral_t<Integer> = true>
	constexpr float scalbnf(float num, Integer exp) noexcept
	{
		return ccm::scalbn(num, exp);
	}

	/**
	 * \brief Long double form of ccm::scalbn with an int exponent.
	 * \param num Value to scale.
	 * \param exp Power of the radix to scale by.
	 * \return The product of num and the floating-point radix raised to exp as a long double.
	 */
	constexpr long double scalbnl(long double num, int exp) noexcept
	{
		return ccm::scalbn<long double>(num, exp);
	}

	/**
	 * \brief Long double form of ccm::scalbn with a long exponent.
	 * \param num Value to scale.
	 * \param exp Power of the radix to scale by.
	 * \return The product of num and the floating-point radix raised to exp as a long double.
	 */
	constexpr long double scalbnl(long double num, long exp) noexcept
	{
		return ccm::scalbn<long double>(num, exp);
	}

	template <typename Integer, _internal::cpp::enable_if_integral_t<Integer> = true>
	constexpr long double scalbnl(long double num, Integer exp) noexcept
	{
		return ccm::scalbn(num, exp);
	}

	/**
	 * \brief Single-precision form of ccm::scalbln.
	 * \param num Value to scale.
	 * \param exp Power of the radix to scale by.
	 * \return The product of num and the floating-point radix raised to exp as a float.
	 */
	constexpr float scalblnf(float num, long int exp) noexcept
	{
		return ccm::scalbln<float>(num, exp);
	}

	/**
	 * \brief Long double form of ccm::scalbln.
	 * \param num Value to scale.
	 * \param exp Power of the radix to scale by.
	 * \return The product of num and the floating-point radix raised to exp as a long double.
	 */
	constexpr long double scalblnl(long double num, long int exp) noexcept
	{
		return ccm::scalbln<long double>(num, exp);
	}

	/**
	 * \}
	 */

CCM_END_NAMESPACE

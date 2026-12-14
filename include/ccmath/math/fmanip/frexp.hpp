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
 * \file ccmath/math/fmanip/frexp.hpp
 * \ingroup fmanip
 * \brief Decomposition into a signed fraction and a power of two.
 */

#pragma once

#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/math/fmanip/__frexp/builtin.hpp"
#include "ccmath/math/fmanip/__frexp/kernel.hpp"
#include "ccmath/math/fmanip/__frexp/policy.hpp"

#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup fmanip
	 * \{
	 */

	/**
	 * \brief Splits a floating-point value into a fraction and a binary exponent.
	 * \tparam T Floating-point type of the argument and result.
	 * \param x Value to decompose.
	 * \param exp Pointer to the integer that receives the exponent.
	 * \return For finite nonzero x, a fraction with the sign of x and magnitude in [0.5, 1). Otherwise, x.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T frexp(T x, int * exp)
	{
		if constexpr (_internal::builtin::has_constexpr_frexp<T>)
		{
			return _internal::builtin::frexp_ct(x, exp);
		}
		else
		{
			if (_internal::support::is_constant_evaluated())
			{
				return _internal::gen::frexp_gen(x, *exp);
			}

			return _internal::rt::frexp_rt(x, *exp);
		}
	}

	/**
	 * \brief Stores the binary exponent in a reference and returns the signed fraction.
	 * \tparam T Floating-point type of the argument and result.
	 * \param x Value to decompose.
	 * \param exp Reference to the integer that receives the exponent.
	 * \return For finite nonzero x, a fraction with the sign of x and magnitude in [0.5, 1). Otherwise, x.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T frexp(T x, int & exp)
	{
		return ccm::frexp(x, &exp);
	}

	/**
	 * \brief Splits an integer into a fraction and a binary exponent after conversion to double.
	 * \tparam Integer Integer type of the input.
	 * \param x Integer to decompose.
	 * \param exp Pointer to the integer that receives the exponent.
	 * \return The signed fraction as a double or zero if x is zero.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double frexp(Integer x, int * exp)
	{
		return ccm::frexp(static_cast<double>(x), exp);
	}

	/**
	 * \brief Stores the binary exponent of an integer in a reference after conversion to double.
	 * \tparam Integer Integer type of the input.
	 * \param x Integer to decompose.
	 * \param exp Reference to the integer that receives the exponent.
	 * \return The signed fraction as a double or zero if x is zero.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double frexp(Integer x, int & exp)
	{
		return ccm::frexp(x, &exp);
	}

	/**
	 * \brief Single-precision form of ccm::frexp.
	 * \param x Value to decompose.
	 * \param exp Pointer to the integer that receives the exponent.
	 * \return For finite nonzero x, a fraction with the sign of x and magnitude in [0.5, 1). Otherwise, x.
	 */
	constexpr float frexpf(float x, int * exp)
	{
		return frexp(x, exp);
	}

	/**
	 * \brief Stores the binary exponent in a reference and returns the signed fraction.
	 * \param x Value to decompose.
	 * \param exp Reference to the integer that receives the exponent.
	 * \return For finite nonzero x, a fraction with the sign of x and magnitude in [0.5, 1). Otherwise, x.
	 */
	constexpr float frexpf(float x, int & exp)
	{
		return frexpf(x, &exp);
	}

	/**
	 * \brief Long double form of ccm::frexp.
	 * \param x Value to decompose.
	 * \param exp Pointer to the integer that receives the exponent.
	 * \return For finite nonzero x, a fraction with the sign of x and magnitude in [0.5, 1). Otherwise, x.
	 */
	constexpr long double frexpl(long double x, int * exp)
	{
		return frexp(x, exp);
	}

	/**
	 * \brief Stores the binary exponent in a reference and returns the signed fraction.
	 * \param x Value to decompose.
	 * \param exp Reference to the integer that receives the exponent.
	 * \return For finite nonzero x, a fraction with the sign of x and magnitude in [0.5, 1). Otherwise, x.
	 */
	constexpr long double frexpl(long double x, int & exp)
	{
		return frexpl(x, &exp);
	}

	/**
	 * \}
	 */

} // namespace ccm

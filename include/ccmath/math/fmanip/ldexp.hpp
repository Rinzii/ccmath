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

#include "ccmath/__internal/support/helpers/internal_ldexp.hpp"
#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/math/fmanip/__ldexp/builtin.hpp"
#include "ccmath/math/fmanip/__ldexp/policy.hpp"

#include <type_traits>

namespace ccm
{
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
	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
	constexpr T ldexp(T num, int exp)
	{
		if (!_internal::support::is_constant_evaluated())
		{
			return _internal::rt::ldexp_rt(num, exp);
		}

		const T reference = _internal::support::helpers::constexpr_ldexp(num, exp);
		if constexpr (_internal::builtin::has_constexpr_ldexp<T>)
		{
			if (_internal::builtin::can_fold(reference, num))
			{
				return _internal::builtin::ldexp_ct(num, exp);
			}
		}

		return reference;
	}

	/**
	 * \brief Scales an integer by a power of two after converting it to double.
	 * \tparam Integer Integer type of the input.
	 * \param num Integer to convert to double before scaling.
	 * \param exp Power of two to scale by.
	 * \return The product of the converted value and two raised to exp as a double.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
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

} // namespace ccm

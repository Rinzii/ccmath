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

#include "ccmath/__internal/support/helpers/internal_ldexp.hpp"
#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/math/fmanip/__scalbn/builtin.hpp"
#include "ccmath/math/fmanip/__scalbn/kernel.hpp"
#include "ccmath/math/fmanip/__scalbn/policy.hpp"

#include <algorithm>
#include <climits>
#include <type_traits>

#if defined(_MSC_VER) && !defined(__clang__)
	#include "ccmath/__internal/predef/compiler_suppression/msvc_compiler_suppression.hpp"

CCM_DISABLE_MSVC_WARNING(4702) // 4702: unreachable code
#endif

namespace ccm
{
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
	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
	constexpr T scalbn(T num, int exp) noexcept
	{
		if (!_internal::support::is_constant_evaluated())
		{
			return _internal::rt::scalbn_rt(num, exp);
		}

		const T reference = _internal::support::helpers::constexpr_ldexp(num, exp);
		if constexpr (_internal::builtin::has_constexpr_scalbn<T>)
		{
			if (_internal::builtin::can_fold(reference, num))
			{
				return _internal::builtin::scalbn_ct(num, exp);
			}
		}

		return reference;
	}

	/**
	 * \brief Scales a floating-point value by a power of the radix with a long exponent.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Value to scale.
	 * \param exp Power of the radix to scale by.
	 * \return The product of num and the floating-point radix raised to exp.
	 */
	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
	constexpr T scalbn(T num, long exp) noexcept
	{
		if (!_internal::support::is_constant_evaluated())
		{
			const long bounded_exp = std::clamp(exp, static_cast<long>(INT_MIN), static_cast<long>(INT_MAX));
			return _internal::rt::scalbn_rt(num, static_cast<int>(bounded_exp));
		}

		const T reference = _internal::support::helpers::constexpr_ldexp(num, exp);
		if constexpr (_internal::builtin::has_constexpr_scalbn<T>)
		{
			if (_internal::builtin::can_fold(reference, num))
			{
				return _internal::builtin::scalbn_ct(num, exp);
			}
		}

		return reference;
	}

	/**
	 * \brief Converts an integer to double and scales it with an int exponent.
	 * \tparam Integer Integer type of the input.
	 * \param num Integer to convert to double before scaling.
	 * \param exp Power of the radix to scale by.
	 * \return The product of the converted value and the floating-point radix raised to exp as a double.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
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
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double scalbn(Integer num, long exp) noexcept
	{
		return ccm::scalbn<double>(static_cast<double>(num), exp);
	}

	/**
	 * \brief Scales a floating-point value by a power of the radix using a long exponent.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Value to scale.
	 * \param exp Power of the radix to scale by.
	 * \return The product of num and the floating-point radix raised to exp.
	 */
	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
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
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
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

} // namespace ccm

#if defined(_MSC_VER) && !defined(__clang__)
CCM_RESTORE_MSVC_WARNING()
#endif

/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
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
	 * \brief Multiplies a number by FLT_RADIX raised to a power
	 * \tparam T Floating-point or integer type.
	 * \param num Floating-point or integer value.
	 * \param exp Integer value.
	 * \return If no errors occur, num multiplied by FLT_RADIX to the power of exp (num×FLT_RADIX^exp) is returned.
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
	 * \brief Multiplies a number by FLT_RADIX raised to a power
	 * \tparam T Floating-point or integer type.
	 * \param num Floating-point or integer value.
	 * \param exp Integer value.
	 * \return If no errors occur, num multiplied by FLT_RADIX to the power of exp (num×FLT_RADIX^exp) is returned.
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
	 * \brief Multiplies a number by FLT_RADIX raised to a power
	 * \tparam Integer Integer type.
	 * \param num Integer value.
	 * \param exp Integer value.
	 * \return If no errors occur, num multiplied by FLT_RADIX to the power of exp (num×FLT_RADIX^exp) is returned as a double.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double scalbn(Integer num, int exp) noexcept
	{
		return ccm::scalbn<double>(static_cast<double>(num), exp);
	}

	/**
	 * \brief Multiplies a number by FLT_RADIX raised to a power
	 * \tparam Integer Integer type.
	 * \param num Integer value.
	 * \param exp Integer value.
	 * \return If no errors occur, num multiplied by FLT_RADIX to the power of exp (num×FLT_RADIX^exp) is returned as a double.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double scalbn(Integer num, long exp) noexcept
	{
		return ccm::scalbn<double>(static_cast<double>(num), exp);
	}

	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
	constexpr T scalbln(T num, long int exp) noexcept
	{
		return ccm::scalbn(num, exp);
	}

	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double scalbln(Integer num, long int exp) noexcept
	{
		return ccm::scalbn<double>(static_cast<double>(num), exp);
	}

	/**
	 * \brief Multiplies a number by FLT_RADIX raised to a power
	 * \param num Floating-point value.
	 * \param exp Integer value.
	 * \return If no errors occur, num multiplied by FLT_RADIX to the power of exp (num×FLT_RADIX^exp) is returned as a float.
	 */
	constexpr float scalbnf(float num, int exp) noexcept
	{
		return ccm::scalbn<float>(num, exp);
	}

	/**
	 * \brief Multiplies a number by FLT_RADIX raised to a power
	 * \param num Floating-point value.
	 * \param exp Integer value.
	 * \return If no errors occur, num multiplied by FLT_RADIX to the power of exp (num×FLT_RADIX^exp) is returned as a float.
	 */
	constexpr float scalbnf(float num, long exp) noexcept
	{
		return ccm::scalbn<float>(num, exp);
	}

	/**
	 * \brief Multiplies a number by FLT_RADIX raised to a power
	 * \param num Floating-point value.
	 * \param exp Integer value.
	 * \return If no errors occur, num multiplied by FLT_RADIX to the power of exp (num×FLT_RADIX^exp) is returned as a long double.
	 */
	constexpr long double scalbnl(long double num, int exp) noexcept
	{
		return ccm::scalbn<long double>(num, exp);
	}

	/**
	 * \brief Multiplies a number by FLT_RADIX raised to a power
	 * \param num Floating-point value.
	 * \param exp Integer value.
	 * \return If no errors occur, num multiplied by FLT_RADIX to the power of exp (num×FLT_RADIX^exp) is returned as a long double.
	 */
	constexpr long double scalbnl(long double num, long exp) noexcept
	{
		return ccm::scalbn<long double>(num, exp);
	}

	constexpr float scalblnf(float num, long int exp) noexcept
	{
		return ccm::scalbln<float>(num, exp);
	}

	constexpr long double scalblnl(long double num, long int exp) noexcept
	{
		return ccm::scalbln<long double>(num, exp);
	}

} // namespace ccm

#if defined(_MSC_VER) && !defined(__clang__)
CCM_RESTORE_MSVC_WARNING()
#endif

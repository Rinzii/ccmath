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

#include "ccmath/__internal/support/fenv/rounding_mode.hpp"
#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/math/expo/__expm1/builtin.hpp"
#include "ccmath/math/expo/__expm1/kernel.hpp"
#include "ccmath/math/expo/__expm1/policy.hpp"

#include <type_traits>

#if defined(_MSC_VER) && !defined(__clang__)
	#include "ccmath/__internal/predef/compiler_suppression/msvc_compiler_suppression.hpp"
CCM_DISABLE_MSVC_WARNING(4702)
#endif

namespace ccm
{

	/**
	 * \brief Computes exp(num) - 1 with improved accuracy near zero.
	 * \tparam T Floating-point type.
	 * \param num Floating-point value.
	 * \return exp(num) - 1.
	 */
	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
	constexpr T expm1(T num)
	{
		if (!_internal::support::is_constant_evaluated())
		{
			return _internal::rt::expm1_rt(num);
		}

		const T reference = _internal::gen::expm1_gen(num);
		if constexpr (_internal::builtin::has_constexpr_expm1<T> &&
					  (!std::is_same_v<T, float> || _internal::support::fenv::constant_eval_rounding_mode() == CCM_FE_TONEAREST))
		{
			if (num >= static_cast<T>(-64) && _internal::builtin::can_fold(reference, num))
			{
				return _internal::builtin::expm1_ct(num);
			}
		}

		return reference;
	}

	/**
	 * \brief Computes exp(num) - 1 after promoting an integer input to double.
	 * \tparam Integer Integral type.
	 * \param num Integer value.
	 * \return exp(num) - 1 as double.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double expm1(Integer num)
	{
		return ccm::expm1<double>(static_cast<double>(num));
	}

	/**
	 * \brief Computes exp(num) - 1 for float.
	 * \param num Floating-point value.
	 * \return exp(num) - 1 as float.
	 */
	constexpr float expm1f(float num)
	{
		return ccm::expm1<float>(num);
	}

	/**
	 * \brief Computes exp(num) - 1 for long double.
	 * \param num Floating-point value.
	 * \return exp(num) - 1 as long double.
	 */
	constexpr long double expm1l(long double num)
	{
		return ccm::expm1<long double>(num);
	}

} // namespace ccm

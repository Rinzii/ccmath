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
 * \file ccmath/math/expo/expm1.hpp
 * \ingroup expo
 * \brief Natural exponentials minus one.
 */

#pragma once

#include "../../__internal/support/fenv/rounding_mode.hpp"
#include "../../__internal/support/fp/range_result.hpp"
#include "../../__internal/support/is_constant_evaluated.hpp"
#include "__expm1/builtin.hpp"
#include "__expm1/kernel.hpp"
#include "__expm1/policy.hpp"

#include <type_traits>

#if defined(_MSC_VER) && !defined(__clang__)
	#include "../../__internal/predef/compiler_suppression/msvc_compiler_suppression.hpp"
CCM_DISABLE_MSVC_WARNING(4702)
#endif

namespace ccm
{
	/**
	 * \addtogroup expo
	 * \{
	 */

	/**
	 * \brief Computes the natural exponential minus one accurately near zero.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Exponent.
	 * \return The difference between the natural exponential of num and one.
	 */
	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
	constexpr T expm1(T num)
	{
		if (_internal::support::fp::is_deterministic_nan(num))
		{
			return _internal::support::fp::nan_from_inputs(num);
		}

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
	 * \brief Computes the natural exponential minus one after converting an integer to double.
	 * \tparam Integer Integer type of the argument.
	 * \param num Integer exponent.
	 * \return The difference between the natural exponential of num and one as a double.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double expm1(Integer num)
	{
		return ccm::expm1<double>(static_cast<double>(num));
	}

	/**
	 * \brief Single-precision form of ccm::expm1.
	 * \param num Exponent.
	 * \return The difference between the natural exponential of num and one as a float.
	 */
	constexpr float expm1f(float num)
	{
		return ccm::expm1<float>(num);
	}

	/**
	 * \brief Long double form of ccm::expm1.
	 * \param num Exponent.
	 * \return The difference between the natural exponential of num and one as a long double.
	 */
	constexpr long double expm1l(long double num)
	{
		return ccm::expm1<long double>(num);
	}

	/**
	 * \}
	 */

} // namespace ccm

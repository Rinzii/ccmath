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
 * \file ccmath/math/expo/exp.hpp
 * \ingroup expo
 * \brief Natural exponentials.
 */

#pragma once

#include "../../__internal/support/fp/range_result.hpp"
#include "../../__internal/support/is_constant_evaluated.hpp"
#include "__exp/builtin.hpp"
#include "__exp/kernel.hpp"
#include "__exp/policy.hpp"

#include <type_traits>

#if defined(_MSC_VER) && !defined(__clang__)
	#include "../../__internal/predef/compiler_suppression/msvc_compiler_suppression.hpp"

CCM_DISABLE_MSVC_WARNING(4702) // 4702: unreachable code
#endif

namespace ccm
{
	/**
	 * \addtogroup expo
	 * \{
	 */

	/**
	 * \brief Raises e to a real exponent.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Exponent.
	 * \return e raised to num.
	 */
	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
	constexpr T exp(T num)
	{
		if (_internal::support::fp::is_deterministic_nan(num))
		{
			return _internal::support::fp::nan_from_inputs(num);
		}

		if (!_internal::support::is_constant_evaluated())
		{
			return _internal::rt::exp_rt(num);
		}

		const T reference = _internal::gen::exp_gen(num);
		if constexpr (_internal::builtin::has_constexpr_exp<T>)
		{
			if (_internal::builtin::can_fold(reference, num))
			{
				return _internal::builtin::exp_ct(num);
			}
		}

		return reference;
	}

	/**
	 * \brief Computes the natural exponential after converting an integer to double.
	 * \tparam Integer Integer type of the argument.
	 * \param num Integer exponent.
	 * \return e raised to num as a double.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double exp(Integer num)
	{
		return ccm::exp<double>(static_cast<double>(num));
	}

	/**
	 * \brief Single-precision form of ccm::exp.
	 * \param num Exponent.
	 * \return e raised to num as a float.
	 */
	constexpr float expf(float num)
	{
		return ccm::exp<float>(num);
	}

	/**
	 * \brief Long double form of ccm::exp.
	 * \param num Exponent.
	 * \return e raised to num as a long double.
	 */
	constexpr long double expl(long double num)
	{
		return ccm::exp<long double>(num);
	}

	/**
	 * \}
	 */

} // namespace ccm

#if defined(_MSC_VER) && !defined(__clang__)
CCM_RESTORE_MSVC_WARNING()
#endif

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
 * \file ccmath/math/expo/exp2.hpp
 * \ingroup expo
 * \brief Powers of two.
 */

#pragma once

#include "../../__internal/support/fp/range_result.hpp"
#include "../../__internal/support/is_constant_evaluated.hpp"
#include "__exp2/builtin.hpp"
#include "__exp2/kernel.hpp"
#include "__exp2/policy.hpp"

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
	 * \brief Raises two to a real exponent.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Exponent.
	 * \return Two raised to num.
	 */
	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
	constexpr T exp2(T num)
	{
		if (_internal::support::fp::is_deterministic_nan(num))
		{
			return _internal::support::fp::nan_from_inputs(num);
		}

		if (!_internal::support::is_constant_evaluated())
		{
			return _internal::rt::exp2_rt(num);
		}

		const T reference = _internal::gen::exp2_gen(num);
		if constexpr (_internal::builtin::has_constexpr_exp2<T>)
		{
			if (_internal::builtin::can_fold(reference, num))
			{
				return _internal::builtin::exp2_ct(num);
			}
		}

		return reference;
	}

	/**
	 * \brief Raises two to an integer exponent converted to double.
	 * \tparam Integer Integer type of the argument.
	 * \param num Integer exponent.
	 * \return Two raised to num as a double.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double exp2(Integer num)
	{
		return ccm::exp2<double>(static_cast<double>(num));
	}

	/**
	 * \brief Single-precision form of ccm::exp2.
	 * \param num Exponent.
	 * \return Two raised to num as a float.
	 */
	constexpr float exp2f(float num)
	{
		return ccm::exp2<float>(num);
	}

	/**
	 * \brief Long double form of ccm::exp2.
	 * \param num Exponent.
	 * \return Two raised to num as a long double.
	 */
	constexpr long double exp2l(long double num)
	{
		return ccm::exp2<long double>(num);
	}

	/**
	 * \}
	 */

} // namespace ccm

#if defined(_MSC_VER) && !defined(__clang__)
CCM_RESTORE_MSVC_WARNING()
#endif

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

#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/math/expo/__exp/builtin.hpp"
#include "ccmath/math/expo/__exp/kernel.hpp"
#include "ccmath/math/expo/__exp/policy.hpp"

#include <type_traits>

#if defined(_MSC_VER) && !defined(__clang__)
	#include "ccmath/__internal/predef/compiler_suppression/msvc_compiler_suppression.hpp"

CCM_DISABLE_MSVC_WARNING(4702) // 4702: unreachable code
#endif

namespace ccm
{

	/**
	 * \brief Computes e raised to the given power
	 * \tparam T floating-point or integer type
	 * \param num floating-point or integer value
	 * \return If no errors occur, the base-e exponential of num (e^num) is returned.
	 */
	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
	constexpr T exp(T num)
	{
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
	 * \brief Computes e raised to the given power
	 * \tparam Integer integer type
	 * \param num integer value
	 * \return If no errors occur, the base-e exponential of num (e^num) is returned as double.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double exp(Integer num)
	{
		return ccm::exp<double>(static_cast<double>(num));
	}

	/**
	 * \brief Computes e raised to the given power
	 * \param num floating-point value
	 * \return If no errors occur, the base-e exponential of num (e^num) is returned as float.
	 */
	constexpr float expf(float num)
	{
		return ccm::exp<float>(num);
	}

	/**
	 * \brief Computes e raised to the given power
	 * \param num floating-point value
	 * \return If no errors occur, the base-e exponential of num (e^num) is returned as double.
	 */
	constexpr long double expl(long double num)
	{
		return ccm::exp<long double>(num);
	}

} // namespace ccm

#if defined(_MSC_VER) && !defined(__clang__)
CCM_RESTORE_MSVC_WARNING()
#endif

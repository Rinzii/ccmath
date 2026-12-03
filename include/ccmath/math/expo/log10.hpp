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

#include "ccmath/__internal/config/compiler.hpp"
#include "ccmath/__internal/predef/unlikely.hpp"
#include "ccmath/__internal/support/fenv/fenv_support.hpp"
#include "ccmath/__internal/support/fp/directional_rounding_utils.hpp"
#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/math/compare/__isnan/kernel.hpp"
#include "ccmath/math/expo/__log10/builtin.hpp"
#include "ccmath/math/expo/__log10/kernel.hpp"
#include "ccmath/math/expo/__log10/policy.hpp"

#include <cerrno>
#include <limits>
#include <type_traits>

#if defined(_MSC_VER) && !defined(__clang__)
	#include "ccmath/__internal/predef/compiler_suppression/msvc_compiler_suppression.hpp"
CCM_DISABLE_MSVC_WARNING(4702)
#endif

namespace ccm
{

	/**
	 * \brief Computes the base-10 logarithm of a floating-point value.
	 * \tparam T Floating-point type.
	 * \param num Floating-point value.
	 * \return Base-10 logarithm of num. Returns -inf for zero and NaN for negative inputs.
	 */
	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
	constexpr T log10(T num)
	{
		if (num == static_cast<T>(1))
		{
			if (_internal::support::is_constant_evaluated())
			{
				return static_cast<T>(0);
			}

#if defined(CCMATH_COMPILER_APPLE_CLANG) || (defined(_MSC_VER) && !defined(__clang__))
			return _internal::support::fp::signed_zero_for_current_mode<T>();
#else
			return static_cast<T>(0);
#endif
		}

		if (num == static_cast<T>(0))
		{
			_internal::support::fenv::set_errno_if_required(ERANGE);
			_internal::support::fenv::raise_except_if_required(CCM_FE_DIVBYZERO);
			return -std::numeric_limits<T>::infinity();
		}

		if (num < static_cast<T>(0))
		{
			_internal::support::fenv::set_errno_if_required(EDOM);
			_internal::support::fenv::raise_except_if_required(CCM_FE_INVALID);
			return -std::numeric_limits<T>::quiet_NaN();
		}

		if (CCM_UNLIKELY(num == std::numeric_limits<T>::infinity()))
		{
			return std::numeric_limits<T>::infinity();
		}

		if (CCM_UNLIKELY(_internal::gen::isnan_gen(num)))
		{
			return std::numeric_limits<T>::quiet_NaN();
		}

		if (!_internal::support::is_constant_evaluated())
		{
			return _internal::rt::log10_rt(num);
		}

		const T reference = _internal::gen::log10_gen(num);
		if constexpr (_internal::builtin::has_constexpr_log10<T>)
		{
			if (_internal::builtin::can_fold(reference, num))
			{
				return _internal::builtin::log10_ct(num);
			}
		}

		return reference;
	}

	/**
	 * \brief Computes base-10 logarithm after promoting an integer input to double.
	 * \tparam Integer Integral type.
	 * \param num Integer value.
	 * \return Base-10 logarithm of num as double.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double log10(Integer num)
	{
		return ccm::log10<double>(static_cast<double>(num));
	}

	/**
	 * \brief Computes the base-10 logarithm of a float.
	 * \param num Floating-point value.
	 * \return Base-10 logarithm as float.
	 */
	constexpr float log10f(float num)
	{
		return ccm::log10<float>(num);
	}

	/**
	 * \brief Computes the base-10 logarithm of a long double.
	 * \param num Floating-point value.
	 * \return Base-10 logarithm as long double.
	 */
	constexpr long double log10l(long double num)
	{
		return ccm::log10<long double>(num);
	}

} // namespace ccm

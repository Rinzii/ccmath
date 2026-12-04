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
#include "ccmath/math/expo/__log/builtin.hpp"
#include "ccmath/math/expo/__log/kernel.hpp"
#include "ccmath/math/expo/__log/policy.hpp"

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
	 * \brief Computes the natural (base e) logarithm (lnx) of a number.
	 * \tparam T The type of the number.
	 * \param num A floating-point or integer value to find the natural logarithm of.
	 * \return If no errors occur, the natural (base-e) logarithm of num (ln(num) or loge(num)) is returned.
	 */
	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
	constexpr T log(const T num) noexcept
	{
		// If the argument is 1, exact zero is returned.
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

		// If the argument is ±0, -∞ is returned.
		if (num == static_cast<T>(0))
		{
			_internal::support::fenv::set_errno_if_required(ERANGE);
			_internal::support::fenv::raise_except_if_required(CCM_FE_DIVBYZERO);
			return -std::numeric_limits<T>::infinity();
		}

		// If the argument is negative, -NaN is returned.
		if (num < static_cast<T>(0))
		{
			_internal::support::fenv::set_errno_if_required(EDOM);
			_internal::support::fenv::raise_except_if_required(CCM_FE_INVALID);
			return -std::numeric_limits<T>::quiet_NaN();
		}

		// If the argument is +∞, +∞ is returned.
		if (CCM_UNLIKELY(num == std::numeric_limits<T>::infinity()))
		{
			return std::numeric_limits<T>::infinity();
		}

		// If the argument is NaN, NaN is returned.
		if (CCM_UNLIKELY(_internal::gen::isnan_gen(num)))
		{
			return std::numeric_limits<T>::quiet_NaN();
		}

		if (!_internal::support::is_constant_evaluated())
		{
			return _internal::rt::log_rt(num);
		}

		const T reference = _internal::gen::log_gen(num);
		if constexpr (_internal::builtin::has_constexpr_log<T>)
		{
			if (_internal::builtin::can_fold(reference, num))
			{
				return _internal::builtin::log_ct(num);
			}
		}

		return reference;
	}

	/**
	 * \brief Computes the natural (base e) logarithm (lnx) of a number.
	 * \tparam Integer The type of the integer.
	 * \param num An integer value to find the natural logarithm of.
	 * \return If no errors occur, the natural (base-e) logarithm of num (ln(num) or loge(num)) is returned.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double log(const Integer num) noexcept
	{
		return ccm::log<double>(static_cast<double>(num));
	}

	/**
	 * \brief Computes the natural (base e) logarithm (lnx) of a number.
	 * \param num A floating-point value to find the natural logarithm of.
	 * \return If no errors occur, the natural (base-e) logarithm of num (ln(num) or loge(num)) is returned.
	 */
	constexpr float logf(const float num) noexcept
	{
		return ccm::log<float>(num);
	}

	/**
	 * \brief Computes the natural (base e) logarithm (lnx) of a number.
	 * \param num A floating-point value to find the natural logarithm of.
	 * \return If no errors occur, the natural (base-e) logarithm of num (ln(num) or loge(num)) is returned.
	 */
	constexpr long double logl(long double num) noexcept
	{
		return ccm::log<long double>(num);
	}

} // namespace ccm

#if defined(_MSC_VER) && !defined(__clang__)
CCM_RESTORE_MSVC_WARNING()
#endif

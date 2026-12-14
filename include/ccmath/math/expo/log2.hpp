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
 * \file ccmath/math/expo/log2.hpp
 * \ingroup expo
 * \brief Binary logarithms.
 */

#pragma once

#include "ccmath/__internal/config/compiler.hpp"
#include "ccmath/__internal/support/fenv/fenv_support.hpp"
#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/math/compare/__isnan/kernel.hpp"
#include "ccmath/math/compare/__signbit/kernel.hpp"
#include "ccmath/math/expo/__log2/builtin.hpp"
#include "ccmath/math/expo/__log2/kernel.hpp"
#include "ccmath/math/expo/__log2/policy.hpp"

#include <limits>
#include <type_traits>

#if defined(_MSC_VER) && !defined(__clang__)
	#include "ccmath/__internal/predef/compiler_suppression/msvc_compiler_suppression.hpp"
CCM_DISABLE_MSVC_WARNING(4702)
#endif

namespace ccm
{
	/**
	 * \addtogroup expo
	 * \{
	 */

	/**
	 * \brief Computes the base-2 logarithm.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Argument of the logarithm.
	 * \return The base-2 logarithm of num. Negative arguments give NaN and either signed zero gives negative infinity.
	 */
	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
	constexpr T log2(T num) noexcept
	{
		// If the argument is ±0, -∞ is returned
		if (num == static_cast<T>(0))
		{
			_internal::support::fenv::set_errno_if_required(ERANGE);
			_internal::support::fenv::raise_except_if_required(CCM_FE_DIVBYZERO);

			return -std::numeric_limits<T>::infinity();
		}

		// If the argument is 1, exact zero is returned.
		if (num == static_cast<T>(1))
		{
			return static_cast<T>(0);
		}

		// If the argument is NaN, NaN is returned.
		if (_internal::gen::isnan_gen(num) || num == std::numeric_limits<T>::infinity())
		{
			return num;
		}

// If the argument is negative, -NaN is returned
#ifdef CCMATH_COMPILER_APPLE_CLANG // Apple clang returns +qNaN
		if (_internal::gen::signbit_gen(num))
		{
			_internal::support::fenv::set_errno_if_required(EDOM);
			_internal::support::fenv::raise_except_if_required(CCM_FE_INVALID);

			return std::numeric_limits<T>::quiet_NaN();
		}
#else // All other major compilers return -qNaN
		if (_internal::gen::signbit_gen(num))
		{
			_internal::support::fenv::set_errno_if_required(EDOM);
			_internal::support::fenv::raise_except_if_required(CCM_FE_INVALID);

			return -std::numeric_limits<T>::quiet_NaN();
		}
#endif

		if (!_internal::support::is_constant_evaluated())
		{
			return _internal::rt::log2_rt(num);
		}

		const T reference = _internal::gen::log2_gen(num);
		if constexpr (_internal::builtin::has_constexpr_log2<T>)
		{
			if (_internal::builtin::can_fold(reference, num))
			{
				return _internal::builtin::log2_ct(num);
			}
		}

		return reference;
	}

	/**
	 * \brief Computes the base-2 logarithm after converting an integer to double.
	 * \tparam Integer Integer type of the argument.
	 * \param num Integer argument of the logarithm.
	 * \return The base-2 logarithm of num as a double.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double log2(Integer num) noexcept
	{
		return ccm::log2<double>(static_cast<double>(num));
	}

	/**
	 * \brief Single-precision form of ccm::log2.
	 * \param num Argument of the logarithm.
	 * \return The base-2 logarithm of num as a float.
	 */
	constexpr float log2f(float num)
	{
		return ccm::log2<float>(num);
	}

	/**
	 * \brief Long double form of ccm::log2.
	 * \param num Argument of the logarithm.
	 * \return The base-2 logarithm of num as a long double.
	 */
	constexpr long double log2l(long double num)
	{
		return ccm::log2<long double>(num);
	}

	/**
	 * \}
	 */

} // namespace ccm

#if defined(_MSC_VER) && !defined(__clang__)
CCM_RESTORE_MSVC_WARNING()
#endif

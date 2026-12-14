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
 * \file ccmath/math/expo/log1p.hpp
 * \ingroup expo
 * \brief Natural logarithms of one plus the argument.
 */

#pragma once

#include "ccmath/__internal/predef/unlikely.hpp"
#include "ccmath/__internal/support/fenv/fenv_support.hpp"
#include "ccmath/__internal/support/fp/range_result.hpp"
#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/math/compare/__isnan/kernel.hpp"
#include "ccmath/math/expo/__log1p/builtin.hpp"
#include "ccmath/math/expo/__log1p/kernel.hpp"
#include "ccmath/math/expo/__log1p/log1p_impl.hpp"
#include "ccmath/math/expo/__log1p/policy.hpp"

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
	 * \addtogroup expo
	 * \{
	 */

	/**
	 * \brief Computes the natural logarithm of one plus the argument accurately near zero.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Increment to one.
	 * \return The natural logarithm of 1 + num. An argument of -1 gives negative infinity and smaller values give NaN.
	 */
	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
	constexpr T log1p(T num)
	{
		if (num == static_cast<T>(0))
		{
			if (!_internal::support::is_constant_evaluated())
			{
				return _internal::rt::log1p_rt(num);
			}

			return _internal::log1p_zero_result(num);
		}

		if (CCM_UNLIKELY(_internal::gen::isnan_gen(num)))
		{
			return std::numeric_limits<T>::quiet_NaN();
		}

		if (num == std::numeric_limits<T>::infinity())
		{
			return std::numeric_limits<T>::infinity();
		}

		if (num == static_cast<T>(-1))
		{
			_internal::support::fenv::set_errno_if_required(ERANGE);
			_internal::support::fenv::raise_except_if_required(CCM_FE_DIVBYZERO);
			return -std::numeric_limits<T>::infinity();
		}

		if (num < static_cast<T>(-1))
		{
			_internal::support::fenv::set_errno_if_required(EDOM);
			_internal::support::fenv::raise_except_if_required(CCM_FE_INVALID);
			return -std::numeric_limits<T>::quiet_NaN();
		}

		if (!_internal::support::is_constant_evaluated())
		{
			return _internal::rt::log1p_rt(num);
		}

		if (_internal::support::fp::constant_inexact_subnormal(num))
		{
			return num;
		}

		const T reference = _internal::gen::log1p_gen(num);
		if constexpr (_internal::builtin::has_constexpr_log1p<T>)
		{
			if (_internal::builtin::can_fold(reference, num))
			{
				return _internal::builtin::log1p_ct(num);
			}
		}

		return reference;
	}

	/**
	 * \brief Computes the logarithm of one plus an integer converted to double.
	 * \tparam Integer Integer type of the argument.
	 * \param num Integer increment to one.
	 * \return The natural logarithm of 1 + num as a double.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double log1p(Integer num)
	{
		return ccm::log1p<double>(static_cast<double>(num));
	}

	/**
	 * \brief Single-precision form of ccm::log1p.
	 * \param num Increment to one.
	 * \return The natural logarithm of 1 + num as a float.
	 */
	constexpr float log1pf(float num)
	{
		return ccm::log1p<float>(num);
	}

	/**
	 * \brief Long double form of ccm::log1p.
	 * \param num Increment to one.
	 * \return The natural logarithm of 1 + num as a long double.
	 */
	constexpr long double log1pl(long double num)
	{
		return ccm::log1p<long double>(num);
	}

	/**
	 * \}
	 */

} // namespace ccm

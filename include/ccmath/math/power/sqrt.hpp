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
 * \file ccmath/math/power/sqrt.hpp
 * \ingroup power
 * \brief Principal square roots of floating-point numbers and integers.
 */

#pragma once

#include "../../__internal/config/errno_constants.hpp"
#include "../../__internal/support/fenv/fenv_support.hpp"
#include "../../__internal/support/fenv/rounding_mode.hpp"
#include "../../__internal/support/fp/directional_rounding_utils.hpp"
#include "../../__internal/support/is_constant_evaluated.hpp"
#include "__sqrt/kernel.hpp"
#include "__sqrt/policy.hpp"

#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup power
	 * \{
	 */

	/**
	 * \brief Computes the principal square root of a floating-point value.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Value whose square root is requested.
	 * \return The square root of num or NaN if num is negative.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T sqrt(T num)
	{
		CCM_IF_CONSTEVAL
		{
#ifndef CCMATH_HAS_PERMISSIVE_ERRNO_CONSTANTS
			if (num < T{0})
			{
				_internal::support::fenv::set_errno_if_required(EDOM);
			}
#endif

			return _internal::gen::sqrt_gen<T>(num);
		}

#if !defined(CCMATH_COMPILER_MSVC) && defined(CCM_CONFIG_HAS_FENV)
		// GCC and Clang can hoist sqrt out of a loop that changes rounding modes.
		return _internal::support::fp::round_in_current_mode<_internal::rt::sqrt_rt<T>>(num);
#else
		return _internal::rt::sqrt_rt<T>(num);
#endif
	}

	/**
	 * \brief Computes a square root after conversion to double.
	 * \tparam Integer Non-floating-point type explicitly convertible to double.
	 * \param num Value to convert to double.
	 * \return The result of the double overload.
	 */
	template <typename Integer, std::enable_if_t<!std::is_floating_point_v<Integer>, bool> = true>
	constexpr double sqrt(Integer num)
	{
		return ccm::sqrt<double>(static_cast<double>(num));
	}

	/**
	 * \brief Single-precision form of ccm::sqrt.
	 * \param num Value whose square root is requested.
	 * \return The principal square root of num as a float.
	 */
	constexpr float sqrtf(float num)
	{
		return ccm::sqrt<float>(num);
	}

	/**
	 * \brief Long double form of ccm::sqrt.
	 * \param num Value whose square root is requested.
	 * \return The principal square root of num as a long double.
	 */
	constexpr long double sqrtl(long double num)
	{
		return ccm::sqrt<long double>(num);
	}

	/**
	 * \}
	 */

} // namespace ccm

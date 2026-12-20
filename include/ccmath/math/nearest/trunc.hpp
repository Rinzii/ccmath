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
 * \file ccmath/math/nearest/trunc.hpp
 * \ingroup nearest
 * \brief Rounding toward zero.
 */

#pragma once

#include "../../__internal/support/fp/range_result.hpp"
#include "../../__internal/support/is_constant_evaluated.hpp"
#include "__trunc/builtin.hpp"
#include "__trunc/kernel.hpp"
#include "__trunc/policy.hpp"

#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup nearest
	 * \{
	 */

	/**
	 * \brief Discards the fractional part of a value.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Value to truncate.
	 * \return The integer part of num in floating-point format, with its sign preserved.
	 */
	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
	constexpr T trunc(T num) noexcept
	{
		if (_internal::support::fp::is_deterministic_nan(num))
		{
			return _internal::support::fp::nan_from_inputs(num);
		}

		if constexpr (_internal::builtin::has_constexpr_trunc<T>)
		{
			if (_internal::support::is_constant_evaluated())
			{
				return _internal::builtin::trunc_ct(num);
			}
		}

		if (_internal::support::is_constant_evaluated())
		{
			return _internal::gen::trunc_gen(num);
		}

		return _internal::rt::trunc_rt(num);
	}

	/**
	 * \brief Converts an integer to double.
	 * \tparam Integer Integral type of the argument.
	 * \param num Integer value.
	 * \return The value of num as a double.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double trunc(Integer num) noexcept
	{
		return static_cast<double>(num);
	}

	/**
	 * \brief Single-precision form of ccm::trunc.
	 * \param num Value to truncate.
	 * \return The truncated value as a float.
	 */
	constexpr float truncf(float num) noexcept
	{
		return ccm::trunc<float>(num);
	}

	/**
	 * \brief Long double form of ccm::trunc.
	 * \param num Value to truncate.
	 * \return The truncated value as a long double.
	 */
	constexpr long double truncl(long double num) noexcept
	{
		return ccm::trunc<long double>(num);
	}

	/**
	 * \}
	 */

} // namespace ccm

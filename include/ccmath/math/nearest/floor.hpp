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
 * \file ccmath/math/nearest/floor.hpp
 * \ingroup nearest
 * \brief Rounding toward negative infinity.
 */

#pragma once

#include "../../__internal/support/fp/range_result.hpp"
#include "../../__internal/support/is_constant_evaluated.hpp"
#include "__floor/builtin.hpp"
#include "__floor/kernel.hpp"
#include "__floor/policy.hpp"

#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup nearest
	 * \{
	 */

	/**
	 * \brief Rounds toward negative infinity.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Value to round.
	 * \return The greatest integer less than or equal to num, in floating-point format.
	 */
	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
	constexpr T floor(T num) noexcept
	{
		if (_internal::support::fp::is_deterministic_nan(num))
		{
			return _internal::support::fp::nan_from_inputs(num);
		}

		if constexpr (_internal::builtin::has_constexpr_floor<T>)
		{
			if (_internal::support::is_constant_evaluated())
			{
				return _internal::builtin::floor_ct(num);
			}
		}

		if (!_internal::support::is_constant_evaluated())
		{
			return _internal::rt::floor_rt(num);
		}

		return _internal::gen::floor_gen(num);
	}

	/**
	 * \brief Converts an integer to double.
	 * \tparam Integer Integral type of the argument.
	 * \param num Integer value.
	 * \return The value of num as a double.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double floor(Integer num) noexcept
	{
		return static_cast<double>(num); // All integers already have a floor value. Just cast to double and return.
	}

	/**
	 * \brief Single-precision form of ccm::floor.
	 * \param num Value to round.
	 * \return The floor as a float.
	 */
	constexpr float floorf(float num) noexcept
	{
		return ccm::floor<float>(num);
	}

	/**
	 * \brief Long double form of ccm::floor.
	 * \param num Value to round.
	 * \return The floor as a long double.
	 */
	constexpr long double floorl(long double num) noexcept
	{
		return ccm::floor<long double>(num);
	}

	/**
	 * \}
	 */

} // namespace ccm

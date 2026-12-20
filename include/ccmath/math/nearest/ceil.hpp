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
 * \file ccmath/math/nearest/ceil.hpp
 * \ingroup nearest
 * \brief Rounding toward positive infinity.
 */

#pragma once

#include "../../__internal/support/fp/range_result.hpp"
#include "../../__internal/support/is_constant_evaluated.hpp"
#include "../compare/__isinf/kernel.hpp"
#include "../compare/__isnan/kernel.hpp"
#include "__ceil/builtin.hpp"
#include "__ceil/policy.hpp"
#include "__trunc/kernel.hpp"

#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup nearest
	 * \{
	 */

	/**
	 * \brief Rounds toward positive infinity.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Value to round.
	 * \return The least integer greater than or equal to num, in floating-point format.
	 */
	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
	constexpr T ceil(T num) noexcept
	{
		if (_internal::support::fp::is_deterministic_nan(num))
		{
			return _internal::support::fp::nan_from_inputs(num);
		}

		if (!_internal::support::is_constant_evaluated())
		{
			return _internal::rt::ceil_rt(num);
		}

		if constexpr (_internal::builtin::has_constexpr_ceil<T>)
		{
			return _internal::builtin::ceil_ct(num);
		}
		else
		{
			// If num is NaN, NaN is returned.
			// If num is ±∞ or ±0, num is returned, unmodified.
			if (_internal::gen::isinf_gen(num) || num == static_cast<T>(0) || _internal::gen::isnan_gen(num))
			{
				return num;
			}

			const T truncated = _internal::gen::trunc_gen(num);
			if (truncated == num || num < static_cast<T>(0))
			{
				return truncated;
			}

			return truncated + static_cast<T>(1);
		}
	}

	/**
	 * \brief Converts an integer to double.
	 * \tparam Integer Integral type of the argument.
	 * \param num Integer value.
	 * \return The value of num as a double.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double ceil(Integer num) noexcept
	{
		return static_cast<double>(num);
	}

	/**
	 * \brief Single-precision form of ccm::ceil.
	 * \param num Value to round.
	 * \return The ceiling as a float.
	 */
	constexpr float ceilf(float num) noexcept
	{
		return ccm::ceil<float>(num);
	}

	/**
	 * \brief Long double form of ccm::ceil.
	 * \param num Value to round.
	 * \return The ceiling as a long double.
	 */
	constexpr long double ceill(long double num) noexcept
	{
		return ccm::ceil<long double>(num);
	}

	/**
	 * \}
	 */

} // namespace ccm

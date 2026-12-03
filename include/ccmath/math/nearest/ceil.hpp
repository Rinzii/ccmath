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
#include "ccmath/math/compare/__isinf/kernel.hpp"
#include "ccmath/math/compare/__isnan/kernel.hpp"
#include "ccmath/math/nearest/__ceil/builtin.hpp"
#include "ccmath/math/nearest/__ceil/policy.hpp"
#include "ccmath/math/nearest/__trunc/kernel.hpp"

#include <limits>
#include <type_traits>

namespace ccm
{

	/**
	 * \brief Computes the smallest integer value not less than num.
	 * \tparam T The type of the number.
	 * \param num A floating-point or integer value.
	 * \return The smallest integer value not less than num.
	 */
	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
	constexpr T ceil(T num) noexcept
	{
		if constexpr (_internal::builtin::has_constexpr_ceil<T>)
		{
			if (_internal::support::is_constant_evaluated())
			{
				return _internal::builtin::ceil_ct(num);
			}
		}

		{
			// If num is NaN, NaN is returned.
			// If num is ±∞ or ±0, num is returned, unmodified.
			if (_internal::gen::isinf_gen(num) || num == static_cast<T>(0) || _internal::gen::isnan_gen(num))
			{
				return num;
			}

			if (!_internal::support::is_constant_evaluated())
			{
				return _internal::rt::ceil_rt(num);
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
	 * \brief Returns the ceiling of an integer input after conversion to double.
	 * \tparam Integer Integral type.
	 * \param num Integer value.
	 * \return num converted to double.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double ceil(Integer num) noexcept
	{
		return static_cast<double>(num);
	}

	/**
	 * \brief Computes the ceiling of a float value.
	 * \param num Floating-point value.
	 * \return Smallest integer value not less than num, as float.
	 */
	constexpr float ceilf(float num) noexcept
	{
		return ccm::ceil<float>(num);
	}

	/**
	 * \brief Computes the ceiling of a double value.
	 * \param num Floating-point value.
	 * \return Smallest integer value not less than num, as double.
	 */
	constexpr long double ceill(long double num) noexcept
	{
		return ccm::ceil<long double>(num);
	}

} // namespace ccm

/// \ingroup nearest

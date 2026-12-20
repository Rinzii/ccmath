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

#include "../../../__internal/predef/unlikely.hpp"
#include "../../../__internal/support/fp/fp_bits.hpp"
#include "../../../__internal/support/fp/range_result.hpp"

#include <limits>
#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::gen
{

	template <typename T>
	constexpr T max(T x, T y) noexcept
	{
		if constexpr (std::is_floating_point_v<T>)
		{
			using FPBits_t = typename support::fp::FPBits<T>;
			const FPBits_t x_bits(x);
			const FPBits_t y_bits(y);

			const bool x_is_nan = x_bits.is_nan();
			const bool y_is_nan = y_bits.is_nan();

			if (CCM_UNLIKELY(x_is_nan && y_is_nan))
			{
				if constexpr (support::fp::deterministic_math)
				{
					return support::fp::nan_from_inputs(x, y);
				}

				return std::numeric_limits<T>::quiet_NaN();
			}

			if (CCM_UNLIKELY(x_is_nan))
			{
				return y;
			}

			if (CCM_UNLIKELY(y_is_nan))
			{
				return x;
			}

			// Preserve IEC 60559 signed-zero behavior for fmax: if both are zero,
			// return +0 when either argument is +0.
			if (CCM_UNLIKELY(x_bits.is_zero() && y_bits.is_zero()))
			{
				return x_bits.is_neg() ? y : x;
			}
		}

		return (x > y) ? x : y;
	}

} // namespace ccm::_internal::gen

/// \endcond

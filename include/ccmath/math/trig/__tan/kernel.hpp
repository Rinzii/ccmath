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

#include "../../../__internal/support/fp/range_result.hpp"
#include "../__cos/kernel.hpp"
#include "../__sin/kernel.hpp"

#include <limits>
#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::gen
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T tan_gen(T num) noexcept
	{
		if constexpr (std::is_same_v<T, float> || std::is_same_v<T, double>)
		{
			using Bits = support::fp::FPBits<T>;
			const Bits bits(num);
			constexpr T tiny = std::is_same_v<T, float> ? static_cast<T>(0x1p-13) : static_cast<T>(0x1p-27);
			if (bits.abs().uintval() <= Bits(tiny).uintval())
			{
				return support::fp::round_with_small_correction(num, bits.sign());
			}
		}

		const T s = sin_gen(num);
		if ((support::fp::deterministic_math || support::is_constant_evaluated()) && support::fp::FPBits<T>{s}.is_nan())
		{
			return s;
		}

		const T c = cos_gen(num);

		if (c == static_cast<T>(0))
		{
			return std::numeric_limits<T>::quiet_NaN();
		}

		return s / c;
	}

} // namespace ccm::_internal::gen

/// \endcond

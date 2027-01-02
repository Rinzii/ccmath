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

#include "../config/abi.hpp"
#include "../cpp/cstdint.hpp"
#include "../cpp/type_traits.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace types
	{
		template <typename T>
		struct NumberPair
		{
			T hi;
			T lo;
		};

		template <typename T>
		cpp::enable_if_t<cpp::is_integral_v<T> && cpp::is_unsigned_v<T>, NumberPair<T>> split(T x)
		{
			constexpr cpp::size_t half_bits_width = sizeof(T) * 4;
			constexpr T Low_mask				  = (T{1} << half_bits_width) - T{1};
			NumberPair<T> result;
			result.lo = x & Low_mask;
			result.hi = x >> half_bits_width;
			return result;
		}
	} // namespace types

CCM_END_INTERNAL_NAMESPACE

/// \endcond

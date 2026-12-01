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

#include "ccmath/__internal/predef/unlikely.hpp"
#include "ccmath/__internal/support/fp/fp_bits.hpp"

#include <limits>
#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::gen
{

	template <typename T>
	constexpr auto fdim(T x, T y) -> std::enable_if_t<std::is_floating_point_v<T>, T>
	{
		using FPBits_t = typename support::fp::FPBits<T>;
		const FPBits_t x_bits(x);
		const FPBits_t y_bits(y);

		if (CCM_UNLIKELY(x_bits.is_nan()))
		{
			return x;
		}

		if (CCM_UNLIKELY(y_bits.is_nan()))
		{
			return y;
		}

		if (x <= y)
		{
			return static_cast<T>(+0.0);
		}

		if (y < static_cast<T>(0.0) && x > std::numeric_limits<T>::max() + y)
		{
			return std::numeric_limits<T>::infinity();
		}

		return x - y;
	}

} // namespace ccm::_internal::gen

/// \endcond

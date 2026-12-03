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

#include "ccmath/math/compare/__isinf/kernel.hpp"
#include "ccmath/math/compare/__isnan/kernel.hpp"
#include "ccmath/math/nearest/__trunc/kernel.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::gen
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T floor_gen(T num) noexcept
	{
		// If num is NaN, NaN is returned.
		// If num is ±∞ or ±0, num is returned, unmodified.
		if (isinf_gen(num) || num == static_cast<T>(0) || isnan_gen(num))
		{
			return num;
		}

		const T truncated = trunc_gen(num);
		if (truncated == num || num > static_cast<T>(0))
		{
			return truncated;
		}

		return truncated - static_cast<T>(1);
	}

} // namespace ccm::_internal::gen

/// \endcond

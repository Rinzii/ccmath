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

#include "../../compare/__isunordered/kernel.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::gen
{

	template <typename T>
	CCM_ALWAYS_INLINE constexpr T min(const T x, const T y) noexcept
	{
		if constexpr (std::is_floating_point_v<T>)
			return extremum<true>(x, y);
		else
			return x < y ? x : y;
	}

} // namespace ccm::_internal::gen

/// \endcond

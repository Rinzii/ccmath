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

#include "../../../__internal/config/abi.hpp"
#include "../../../__internal/cpp/type_traits.hpp"
#include "../../compare/__isunordered/kernel.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace gen
	{
		template <typename T>
		CCM_ALWAYS_INLINE constexpr T min(const T x, const T y) noexcept
		{
			if constexpr (cpp::is_floating_point_v<T>)
			{
				return extremum<true>(x, y);
			}
			else
			{
				return x < y ? x : y;
			}
		}
	} // namespace gen

CCM_END_INTERNAL_NAMESPACE

/// \endcond

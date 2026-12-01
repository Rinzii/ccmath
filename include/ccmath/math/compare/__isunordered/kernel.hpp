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

#include "ccmath/math/compare/__isnan/kernel.hpp"
#include "ccmath/math/compare/__isunordered/builtin.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::gen
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr bool isunordered_gen(T x, T y) noexcept
	{
		if constexpr (builtin::has_constexpr_isunordered<T>)
		{
			return builtin::isunordered_ct(x, y);
		}
		else
		{
			return isnan_gen(x) || isnan_gen(y);
		}
	}

} // namespace ccm::_internal::gen

/// \endcond

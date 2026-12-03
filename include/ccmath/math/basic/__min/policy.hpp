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

#include "ccmath/__internal/math/policy/type_split.hpp"
#include "ccmath/math/basic/__min/builtin.hpp"
#include "ccmath/math/basic/__min/kernel.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	[[nodiscard]] inline T fmin_rt(T x, T y) noexcept
	{
		if constexpr (builtin::has_runtime_fmin<T>)
		{
			return builtin::fmin_rt(x, y);
		}
		else
		{
			return gen::min(x, y);
		}
	}

} // namespace ccm::_internal::rt

/// \endcond

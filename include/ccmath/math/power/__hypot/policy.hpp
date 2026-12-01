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
#include "ccmath/math/power/__hypot/builtin.hpp"
#include "ccmath/math/power/__hypot/kernel.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	[[nodiscard]] inline T hypot_rt(T x, T y) noexcept
	{
		if constexpr (builtin::has_runtime_hypot<T>)
		{
			return builtin::hypot_rt(x, y);
		}
		else
		{
			const auto scalar = [](T lhs, T rhs)
			{
				return gen::hypot_gen(lhs, rhs);
			};
			return scalar(x, y);
		}
	}

} // namespace ccm::_internal::rt

/// \endcond

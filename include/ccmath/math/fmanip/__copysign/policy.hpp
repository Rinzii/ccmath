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

#include "ccmath/math/fmanip/__copysign/builtin.hpp"
#include "ccmath/math/fmanip/__copysign/kernel.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	[[nodiscard]] inline T copysign_rt(T x, T y) noexcept
	{
		if constexpr (builtin::has_runtime_copysign<T>)
		{
			return builtin::copysign_rt(x, y);
		}
		else
		{
			return gen::copysign_gen(x, y);
		}
	}

} // namespace ccm::_internal::rt

/// \endcond

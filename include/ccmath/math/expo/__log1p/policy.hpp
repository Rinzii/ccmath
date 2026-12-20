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

#include "builtin.hpp"
#include "kernel.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	[[nodiscard]] T log1p_rt(T num) noexcept
	{
		// TODO(IanP): Improve double accuracy before adding the FE_TONEAREST guard.
		if constexpr (builtin::has_runtime_log1p<T>)
		{
			return builtin::log1p_rt(num);
		}
		else
		{
			return gen::log1p_gen(num);
		}
	}

} // namespace ccm::_internal::rt

/// \endcond

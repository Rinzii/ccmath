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

#include "ccmath/__internal/config/compiler.hpp"
#include "ccmath/__internal/math/nearest/trunc_scalar.hpp"
#include "ccmath/__internal/math/policy/type_split.hpp"
#include "ccmath/math/nearest/__floor/builtin.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	[[nodiscard]] inline T floor_rt(T num) noexcept
	{
#ifndef CCMATH_COMPILER_GCC
		if constexpr (builtin::has_runtime_floor<T>)
		{
			return builtin::floor_rt(num);
		}
		else
#endif
		{
			return detail::floor_scalar(num);
		}
	}

} // namespace ccm::_internal::rt

/// \endcond

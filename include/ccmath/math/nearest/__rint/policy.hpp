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

#include "../../../__internal/config/compiler/gcc.hpp"
#include "../../../__internal/math/policy/type_split.hpp" // IWYU pragma: keep
#include "../../../__internal/support/fenv/rounding_mode.hpp"
#include "../../../__internal/support/fp/directional_rounding_utils.hpp"
#include "builtin.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	[[nodiscard]] inline T rint_rt(T num) noexcept
	{
#ifdef CCMATH_COMPILER_GCC
		if constexpr (builtin::has_runtime_rint<T> && std::is_same_v<T, float>)
		{
			return builtin::rint_rt(num);
		}
		else
		{
			return support::fp::directional_round(num, support::fenv::get_rounding_mode());
		}
#else
		if constexpr (builtin::has_runtime_rint<T>)
		{
			return builtin::rint_rt(num);
		}
		else
		{
			return support::fp::directional_round(num, support::fenv::get_rounding_mode());
		}
#endif
	}

} // namespace ccm::_internal::rt

/// \endcond

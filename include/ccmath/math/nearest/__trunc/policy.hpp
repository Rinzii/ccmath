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
#include "../../../__internal/math/nearest/trunc_scalar.hpp"
#include "../../../__internal/math/policy/type_split.hpp" // IWYU pragma: keep
#include "builtin.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	[[nodiscard]] inline T trunc_rt(T num) noexcept
	{
#ifndef CCMATH_COMPILER_GCC
		if constexpr (builtin::has_runtime_trunc<T>)
		{
			return builtin::trunc_rt(num);
		}
		else
#endif
		{
			return detail::trunc_scalar(num);
		}
	}

} // namespace ccm::_internal::rt

/// \endcond

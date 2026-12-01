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
#include "ccmath/math/basic/__fabs/builtin.hpp"
#include "ccmath/math/basic/__fabs/kernel.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	[[nodiscard]] T fabs_rt(T num) noexcept
	{
		if constexpr (builtin::has_runtime_abs<T>)
		{
			return builtin::abs_rt(num);
		}
		else
		{
			return gen::abs(num);
		}
	}

} // namespace ccm::_internal::rt

/// \endcond

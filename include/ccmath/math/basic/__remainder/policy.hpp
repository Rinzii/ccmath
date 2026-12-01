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
#include "ccmath/math/basic/__remainder/builtin.hpp"
#include "ccmath/math/basic/__remainder/system.hpp"
#include "ccmath/math/basic/__remquo/kernel.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	[[nodiscard]] inline T remainder_rt(T x, T y) noexcept
	{
#if defined(CCM_CONFIG_SYSTEM_MATH)
		return detail::sys::remainder_call(x, y);
#else
		if constexpr (builtin::has_runtime_remainder<T>)
		{
			return builtin::remainder_rt(x, y);
		}
		else
		{
			// No builtin and no system math, so reuse the exact remquo reduction. It rounds the
			// quotient to nearest, ties-to-even, and covers the special cases, unlike the trunc
			// formula that the other no-builtin basic fallbacks share.
			int quotient = 0;
			return gen::remquo_gen<T>(x, y, &quotient);
		}
#endif
	}

} // namespace ccm::_internal::rt

/// \endcond

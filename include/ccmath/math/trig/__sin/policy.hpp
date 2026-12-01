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
#include "ccmath/math/trig/__sin/builtin.hpp"
#include "ccmath/math/trig/__sin/kernel.hpp"
#include "ccmath/math/trig/__sin/system.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	[[nodiscard]] inline T sin_rt(T num) noexcept
	{
#if defined(CCM_CONFIG_SYSTEM_MATH)
		return detail::sys::sin_call(num);
#else
		if constexpr (builtin::has_runtime_sin<T>)
		{
			return builtin::sin_rt(num);
		}
		else
		{
			const auto scalar = [](T value)
			{
				return gen::sin_gen(value);
			};
			return scalar(num);
		}
#endif
	}

} // namespace ccm::_internal::rt

/// \endcond

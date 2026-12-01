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
#include "ccmath/math/misc/__gamma/builtin.hpp"
#include "ccmath/math/misc/__gamma/gamma_impl.hpp"
#include "ccmath/math/misc/__gamma/system.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	[[nodiscard]] inline T gamma_rt(T num) noexcept
	{
#if defined(CCM_CONFIG_SYSTEM_MATH)
		return detail::sys::gamma_call(num);
#else
		if constexpr (builtin::has_runtime_gamma<T>)
		{
			return builtin::gamma_rt(num);
		}
		else
		{
			const auto scalar = [](T value)
			{
				return detail::dispatch_float_double(value, _internal::gamma_float, _internal::gamma_double);
			};
			return scalar(num);
		}
#endif
	}

} // namespace ccm::_internal::rt

/// \endcond

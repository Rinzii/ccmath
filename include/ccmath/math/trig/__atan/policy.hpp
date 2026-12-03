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
#include "ccmath/__internal/math/trig/inv_trig_impl.hpp"
#include "ccmath/math/trig/__atan/builtin.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	[[nodiscard]] inline T atan_rt(T num) noexcept
	{
		if constexpr (builtin::has_runtime_atan<T>)
		{
			return builtin::atan_rt(num);
		}
		else
		{
			const auto scalar = [](T value)
			{
				return detail::dispatch_float_double(value, impl::atan_float, impl::atan_double);
			};
			return scalar(num);
		}
	}

} // namespace ccm::_internal::rt

/// \endcond

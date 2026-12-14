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

#include "ccmath/__internal/math/trig/inv_trig_impl.hpp"
#include "ccmath/math/trig/__acos/builtin.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	[[nodiscard]] inline T acos_rt(T num) noexcept
	{
		if constexpr (builtin::has_runtime_acos<T>)
		{
			return builtin::acos_rt(num);
		}
		else if constexpr (std::is_same_v<T, long double>)
		{
			return impl::asin_acos_long_double<impl::acos_double>(num);
		}
		else
		{
			return impl::acos_impl(num);
		}
	}

} // namespace ccm::_internal::rt

/// \endcond

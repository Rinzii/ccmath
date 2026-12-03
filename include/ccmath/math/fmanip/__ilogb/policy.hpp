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

#include "ccmath/__internal/math/fmanip/ilogb_impl.hpp"
#include "ccmath/__internal/math/policy/type_split.hpp"
#include "ccmath/math/fmanip/__ilogb/builtin.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	[[nodiscard]] inline int ilogb_rt(T num) noexcept
	{
		if constexpr (builtin::has_runtime_ilogb<T>)
		{
			return builtin::ilogb_rt(num);
		}
		else
		{
			return impl::ilogb_impl(num);
		}
	}

} // namespace ccm::_internal::rt

/// \endcond

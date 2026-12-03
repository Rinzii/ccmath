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
#include "ccmath/math/fmanip/__nextafter/builtin.hpp"
#include "ccmath/math/fmanip/__nextafter/kernel.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	[[nodiscard]] inline T nextafter_rt(T x, T y) noexcept
	{
		if constexpr (builtin::has_runtime_nextafter<T>)
		{
			return builtin::nextafter_rt(x, y);
		}
		else
		{
			return gen::nextafter_gen(x, y);
		}
	}

} // namespace ccm::_internal::rt

/// \endcond

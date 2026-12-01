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
#include "ccmath/math/power/__cbrt/builtin.hpp"
#include "ccmath/math/power/__cbrt/kernel.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	[[nodiscard]] inline T cbrt_rt(T num) noexcept
	{
		if constexpr (builtin::has_runtime_cbrt<T>)
		{
			return builtin::cbrt_rt(num);
		}
		else
		{
			const auto scalar = [](T value)
			{
				return gen::cbrt_gen(value);
			};
			return scalar(num);
		}
	}

} // namespace ccm::_internal::rt

/// \endcond

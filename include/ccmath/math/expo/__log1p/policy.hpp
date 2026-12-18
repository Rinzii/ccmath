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

#include "../../../__internal/math/policy/type_split.hpp"
#include "builtin.hpp"
#include "log1p_impl.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	[[nodiscard]] T log1p_rt(T num) noexcept
	{
		// TODO(IanP): Improve double accuracy before adding the FE_TONEAREST guard.
		if constexpr (builtin::has_runtime_log1p<T>)
		{
			return builtin::log1p_rt(num);
		}
		else
		{
			const auto scalar = [](T value)
			{
				return detail::dispatch_float_double(value, _internal::log1p_float, _internal::log1p_double);
			};
			return scalar(num);
		}
	}

} // namespace ccm::_internal::rt

/// \endcond

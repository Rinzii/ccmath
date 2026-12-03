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
#include "ccmath/math/expo/__log1p/builtin.hpp"
#include "ccmath/math/expo/__log1p/log1p_impl.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	[[nodiscard]] inline T log1p_rt(T num) noexcept
	{
		// TODO(IanP): add the FE_TONEAREST guard the other expo runtime headers use once the generic
		// log1p double kernel meets the accuracy contract. It is not accurate enough yet, so routing
		// directed rounding to it would regress log1p below the libm builtin used here in every mode.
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

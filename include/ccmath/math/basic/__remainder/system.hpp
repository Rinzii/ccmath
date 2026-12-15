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

#include "../../../__internal/math/accel/system/system_math.hpp"

#if defined(CCM_CONFIG_SYSTEM_MATH)

	#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt::detail::sys
{

	template <typename T>
	[[nodiscard]] inline T remainder_call(T x, T y)
	{
		if constexpr (std::is_same_v<T, float>)
		{
			return ::remainderf(x, y);
		}
		else
		{
			return ::remainder(static_cast<double>(x), static_cast<double>(y));
		}
	}

} // namespace ccm::_internal::rt::detail::sys

/// \endcond

#endif // CCM_CONFIG_SYSTEM_MATH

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

	// Expensive transcendentals. The runtime path uses these only under FE_TONEAREST, since libm is
	// not correctly rounded in the directed modes (the kernel handles those, like the builtin path).
	template <typename T>
	[[nodiscard]] inline T exp2_call(T x)
	{
		if constexpr (std::is_same_v<T, float>)
		{
			return ::exp2f(x);
		}
		else
		{
			return ::exp2(static_cast<double>(x));
		}
	}

} // namespace ccm::_internal::rt::detail::sys

/// \endcond

#endif // CCM_CONFIG_SYSTEM_MATH

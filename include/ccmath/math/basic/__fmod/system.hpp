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

	// fmod and remainder are exact in every rounding mode, so they are routed unconditionally. The
	// generic *_rt formula (x - trunc(x / y) * y) loses all precision for large quotients, and the
	// exact kernel cannot be reached here without pulling the nearest dispatch (and pp) back in.
	template <typename T>
	[[nodiscard]] inline T fmod_call(T x, T y)
	{
		if constexpr (std::is_same_v<T, float>)
		{
			return ::fmodf(x, y);
		}
		else
		{
			return ::fmod(static_cast<double>(x), static_cast<double>(y));
		}
	}

} // namespace ccm::_internal::rt::detail::sys

/// \endcond

#endif // CCM_CONFIG_SYSTEM_MATH

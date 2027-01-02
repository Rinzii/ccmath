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

#include "abi.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace config
	{
		// Only unrecognized long double formats use the double fallback.
		constexpr bool reduced_precision_powl_fallback_enabled() noexcept
		{
#ifdef CCM_CONFIG_DISABLE_REDUCED_PRECISION_POWL
			return false;
#else
			return true;
#endif
		}
	} // namespace config

CCM_END_INTERNAL_NAMESPACE

/// \endcond

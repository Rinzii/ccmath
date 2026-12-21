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

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::config
{

	// The fallback switch only applies to unrecognized long double formats.
	constexpr bool reduced_precision_powl_fallback_enabled() noexcept
	{
#ifdef CCM_CONFIG_DISABLE_REDUCED_PRECISION_POWL
		return false;
#else
		return true;
#endif
	}

} // namespace ccm::_internal::config

/// \endcond

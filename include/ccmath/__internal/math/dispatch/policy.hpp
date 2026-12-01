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
namespace ccm::_internal::dispatch
{

	enum class source : unsigned char
	{
		eKernel,
		eBuiltin,
		eSystem,
		eHardware,
	};

	enum class transport : unsigned char
	{
		eScalarDirect,
		eLegacySimdSplat,
	};

	enum class rounding_mode : unsigned char
	{
		eNearest,
		eDownward,
		eUpward,
		eTowardZero,
		eUnsupported,
	};

} // namespace ccm::_internal::dispatch

/// \endcond

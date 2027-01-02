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

#include "../config/abi.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace support
	{
		[[noreturn]] inline void unreachable()
		{
#if defined(_MSC_VER) && !defined(__clang__)
			__assume(false);
#elif defined(__GNUC__) || defined(__clang__)
			__builtin_unreachable();
#else
			static_cast<void>(0);
#endif
		}
	} // namespace support

CCM_END_INTERNAL_NAMESPACE

/// \endcond

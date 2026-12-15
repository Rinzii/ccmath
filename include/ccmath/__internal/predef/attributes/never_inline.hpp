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

#include "../has_attribute.hpp"

#ifndef CCM_NEVER_INLINE
	#if CCM_HAS_ATTR(__noinline__)
		#define CCM_NEVER_INLINE __attribute__((noinline))
	#elif CCM_HAS_DECLSPEC_ATTR(noinline)
		#define CCM_NEVER_INLINE __declspec(noinline)
	#else
		#define CCM_NEVER_INLINE
	#endif
#endif

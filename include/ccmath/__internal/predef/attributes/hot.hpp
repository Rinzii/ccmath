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

#include "ccmath/__internal/predef/has_attribute.hpp"

#ifndef CCM_ATTR_HOT
	#if CCM_HAS_ATTR(__hot__)
		#define CCM_ATTR_HOT __attribute__((__hot__))
	#else
		#define CCM_ATTR_HOT
	#endif
#endif

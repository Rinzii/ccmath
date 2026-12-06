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

#ifndef CCM_ATTR_COLD
	#if CCM_HAS_ATTR(__cold__)
		#define CCM_ATTR_COLD __attribute__((__cold__))
	#else
		#define CCM_ATTR_COLD
	#endif
#endif

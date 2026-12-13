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

#ifndef CCM_ATTR_CONST
	#if CCM_HAS_ATTR(__const__)
		#define CCM_ATTR_CONST __attribute__((__const__))
	#else
		#define CCM_ATTR_CONST
	#endif
#endif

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

#include "../../../config/freestanding.hpp"

// Enable system math on MSVC by default and clang-cl when explicitly requested.
#if defined(_MSC_VER) && (!defined(__clang__) || defined(CCM_CONFIG_FORCE_SYSTEM_MATH)) && !defined(CCM_CONFIG_DISABLE_SYSTEM_MATH) &&                         \
	!defined(CCM_CONFIG_FREESTANDING) && !defined(CCM_CONFIG_DETERMINISTIC) && __has_include(<math.h>)
	#define CCM_CONFIG_SYSTEM_MATH 1
#endif

#if defined(CCM_CONFIG_MSVC_ZC_CMATH) && (!defined(_MSC_VER) || defined(__clang__) || _MSC_VER < 1952)
	#error "CCM_CONFIG_MSVC_ZC_CMATH requires MSVC 19.52 or newer with /Zc:cmath"
#endif

#ifdef CCM_CONFIG_SYSTEM_MATH
	#include <math.h>
#endif

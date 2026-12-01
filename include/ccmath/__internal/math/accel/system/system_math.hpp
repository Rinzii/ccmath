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

#include "ccmath/__internal/config/freestanding.hpp"

// MSVC runtime calls UCRT. FORCE adds clang-cl. Deterministic mode skips it.
#if !defined(CCM_CONFIG_DISABLE_SYSTEM_MATH) && !defined(CCM_CONFIG_FREESTANDING) && !defined(CCM_CONFIG_DETERMINISTIC) && defined(_MSC_VER) &&                \
	(defined(CCM_CONFIG_FORCE_SYSTEM_MATH) || !defined(__clang__))
	#if __has_include(<corecrt_math.h>)
		#define CCM_CONFIG_SYSTEM_MATH 1
	#endif
#endif

#if defined(CCM_CONFIG_MSVC_ZC_CMATH) && (!defined(_MSC_VER) || defined(__clang__) || _MSC_VER < 1952)
	#error "CCM_CONFIG_MSVC_ZC_CMATH needs MSVC 19.52 or newer built with /Zc:cmath"
#endif

#if defined(CCM_CONFIG_SYSTEM_MATH)

	#if defined(CCM_CONFIG_MSVC_ZC_CMATH)
		// /Zc:cmath swaps <math.h> for its noexcept LLVM libc header.
		#include <math.h>
	#else
		#include <corecrt_math.h>
	#endif

#endif // CCM_CONFIG_SYSTEM_MATH

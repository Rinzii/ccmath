/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

/*
 * Currently identifiable SIMD instruction sets:
 * 		x86:
 * 			- SSE2
 * 			- SSE4.1
 * 			- SSE4.2
 * 			- AVX2
 *
 * 		ARM:
 * 			- NEON
 */

#pragma once

#include "check_scalar_support.hpp"

#if defined(CCM_CONFIG_DISABLE_RUNTIME_SIMD) || defined(CCM_CONFIG_DETERMINISTIC) || defined(CCM_CONFIG_FREESTANDING)
	#undef CCM_CONFIG_USE_RT_SIMD
#elif !defined(CCM_CONFIG_USE_RT_SIMD)
	#define CCM_CONFIG_USE_RT_SIMD 1
#endif

#ifdef CCM_CONFIG_USE_RT_SIMD
	#if defined(CCMATH_HAS_SCALAR_SSE2)
		#define CCMATH_HAS_SIMD		 1
		#define CCMATH_HAS_SIMD_SSE2 1
		#if defined(CCMATH_HAS_SCALAR_SSE4_1)
			#define CCMATH_HAS_SIMD_SSE4_1 1
		#endif
		#if defined(__SSE4_2__) || defined(CCM_CONFIG_RT_SIMD_HAS_SSE4_2) || (defined(CCMATH_COMPILER_MSVC) && defined(__AVX__))
			#define CCMATH_HAS_SIMD_SSE4_2 1
		#endif
		#if (defined(CCMATH_HAS_SIMD_SSE4_1) && defined(CCMATH_HAS_SIMD_SSE4_2)) || defined(CCM_CONFIG_RT_SIMD_HAS_SSE4)
			#define CCMATH_HAS_SIMD_SSE4 1
		#endif
		#if defined(__AVX2__) || defined(CCM_CONFIG_RT_SIMD_HAS_AVX2)
			#define CCMATH_HAS_SIMD_AVX2 1
		#endif
		#if defined(CCMATH_HAS_SCALAR_FMA3)
			#define CCMATH_HAS_SIMD_FMA3 1
			#define CCMATH_HAS_SIMD_FMA	 1
		#elif defined(CCM_CONFIG_RT_SIMD_HAS_FMA) && !defined(CCM_CONFIG_DISABLE_RUNTIME_BUILTIN_FMA)
			#define CCMATH_HAS_SIMD_FMA 1
		#endif
	#elif defined(__ARM_NEON) || defined(__ARM_NEON__) || defined(CCM_CONFIG_RT_SIMD_HAS_NEON) || defined(CCMATH_HAS_SCALAR_NEON64)
		#define CCMATH_HAS_SIMD		 1
		#define CCMATH_HAS_SIMD_NEON 1
		#if defined(CCMATH_HAS_SCALAR_NEON64)
			#define CCMATH_HAS_SIMD_NEON64 1
		#endif
	#endif
#endif

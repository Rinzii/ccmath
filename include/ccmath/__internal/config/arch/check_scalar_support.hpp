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

#include "../compiler/msvc.hpp"
#include "../freestanding.hpp"
#include "targets/arm.hpp"
#include "targets/x86.hpp"

// Disabling packed SIMD still allows scalar instructions.
#if !defined(CCM_CONFIG_DETERMINISTIC) && !defined(CCM_CONFIG_FREESTANDING)
	// x87 requires the 80-bit long double ABI.
	#if defined(CCM_TARGET_ARCH_X86) && (defined(__GNUC__) || defined(__clang__)) && !defined(_MSC_VER) && !defined(__SOFTFP__) &&                             \
		!defined(CCM_CONFIG_DISABLE_INLINE_ASM) && defined(__LDBL_MANT_DIG__) && __LDBL_MANT_DIG__ == 64 && __LDBL_MAX_EXP__ == 16384
		#define CCMATH_HAS_SCALAR_X87 1
	#endif
	#if defined(CCM_TARGET_ARCH_X86) &&                                                                                                                        \
		(defined(__SSE2__) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2) || defined(CCM_CONFIG_RT_SIMD_HAS_SSE2) || defined(_M_X64))
		#define CCMATH_HAS_SCALAR_SSE2 1
		#if defined(__SSE4_1__) || defined(CCM_CONFIG_RT_SIMD_HAS_SSE4_1) || (defined(CCMATH_COMPILER_MSVC) && defined(__AVX__))
			#define CCMATH_HAS_SCALAR_SSE4_1 1
		#endif
		#if !defined(CCM_CONFIG_DISABLE_RUNTIME_BUILTIN_FMA) && (defined(__FMA__) || (defined(CCMATH_COMPILER_MSVC) && defined(__AVX2__)))
			#define CCMATH_HAS_SCALAR_FMA3 1
		#endif
	#elif defined(CCM_TARGET_ARCH_AARCH64) &&                                                                                                                  \
		(defined(__ARM_NEON) || defined(__ARM_NEON__) || defined(CCM_CONFIG_RT_SIMD_HAS_NEON) || (defined(_M_ARM64) && !defined(_M_ARM64EC)))
		#define CCMATH_HAS_SCALAR_NEON64 1
	#endif
#endif

// Deterministic builds use software FMA.
#if defined(CCM_CONFIG_DETERMINISTIC) || defined(CCMATH_HAS_SCALAR_FMA3) ||                                                                                    \
	(defined(CCMATH_HAS_SCALAR_NEON64) && !defined(CCM_CONFIG_DISABLE_RUNTIME_BUILTIN_FMA))
	#define CCMATH_USE_FUSED_MULTIPLY_ADD 1
#endif

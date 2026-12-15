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

/// x86 Architecture
// VS defines: _M_IX86
// GCC defines: i386, __i386, __i386__
#if defined(_M_IX86) || defined(__i386__) || defined(__i386) || defined(i386)
	#define CCMATH_TARGET_ARCH_X86 1
	#define CCM_TARGET_ARCH_X86_32 1

/// x86_64 Architecture
// VS defines: _M_X64 and _M_AMD64
// GCC defines: __amd64__, __amd64, __x86_64__, and __x86_64
#elif !defined(_M_ARM64EC) && !defined(__arm64ec__) &&                                                                                                         \
	(defined(_M_X64) || defined(_M_AMD64) || defined(__amd64__) || defined(__amd64) || defined(__x86_64__) || defined(__x86_64))
	#define CCMATH_TARGET_ARCH_X64 1
	#define CCM_TARGET_ARCH_X86_64 1
#endif

#if defined(CCM_TARGET_ARCH_X86_32) || defined(CCM_TARGET_ARCH_X86_64)
	#define CCMATH_TARGET_ARCH_IS_X86_BASED 1
	#define CCM_TARGET_ARCH_X86				1
#endif

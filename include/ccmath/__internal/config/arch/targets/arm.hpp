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

/// ARM Architecture
// VS defines: _M_ARM
// GCC defines: __arm__
#if defined(_M_ARM) || defined(__arm__) || defined(__thumb__)
	#define CCM_TARGET_ARCH_AARCH32		 3
	#define CCM_TARGET_ARCH_IS_ARM_BASED 1
	#define CCM_TARGET_ARCH_ARM32		 CCM_TARGET_ARCH_AARCH32
	#define CCM_TARGET_ARCH_ARM			 1
#endif

/// ARM64 Architecture
// VS defines: _M_ARM64
// GCC defines: __aarch64__
#if defined(_M_ARM64) || defined(_M_ARM64EC) || defined(__aarch64__) || defined(__arm64__) || defined(__arm64ec__)
	#define CCM_TARGET_ARCH_AARCH64		 4
	#define CCM_TARGET_ARCH_IS_ARM_BASED 1
	#define CCM_TARGET_ARCH_ARM64		 CCM_TARGET_ARCH_AARCH64
	#define CCM_TARGET_ARCH_ARM			 1
#endif

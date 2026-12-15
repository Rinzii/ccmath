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

#if defined(__wasm32__) || defined(__wasm32)
	#define CCM_TARGET_ARCH_WASM32 1
	#define CCM_TARGET_ARCH_WASM   1
#endif

#if defined(__wasm64__) || defined(__wasm64)
	#define CCM_TARGET_ARCH_WASM64 1
	#define CCM_TARGET_ARCH_WASM   1
#endif

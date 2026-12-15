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

/// Intel DPC++ Compiler
#ifdef __INTEL_LLVM_COMPILER
	#define CCMATH_COMPILER_INTEL
	#define CCMATH_COMPILER_INTEL_VER __INTEL_LLVM_COMPILER
#endif

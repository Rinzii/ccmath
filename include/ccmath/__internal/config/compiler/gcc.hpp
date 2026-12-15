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

/// GCC
#if defined(__GNUC__) && !defined(__clang__) && !defined(__EDG__) && !defined(__NVCOMPILER) && !defined(__NVCOMPILER_LLVM__) && !defined(__CUDACC__)
	#define CCMATH_COMPILER_GCC
	#define CCMATH_COMPILER_GCC_VER		  ((__GNUC__ * 10000) + (__GNUC_MINOR__ * 100) + __GNUC_PATCHLEVEL__)
	#define CCMATH_COMPILER_GCC_VER_MAJOR __GNUC__
	#define CCMATH_COMPILER_GCC_VER_MINOR __GNUC_MINOR__
	#define CCMATH_COMPILER_GCC_VER_PATCH __GNUC_PATCHLEVEL__
#endif

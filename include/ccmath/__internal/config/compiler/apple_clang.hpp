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

/// Apple Clang
#if defined(__apple_build_version__) && defined(__clang__) && !defined(__CUDA__) && !defined(__HIP__)
	#define CCMATH_COMPILER_APPLE_CLANG
	#define CCMATH_COMPILER_APPLE_CLANG_VER		  ((__clang_major__ * 10000) + (__clang_minor__ * 100) + __clang_patchlevel__)
	#define CCMATH_COMPILER_APPLE_CLANG_VER_MAJOR __clang_major__
	#define CCMATH_COMPILER_APPLE_CLANG_VER_MINOR __clang_minor__
	#define CCMATH_COMPILER_APPLE_CLANG_VER_PATCH __clang_patchlevel__
#endif

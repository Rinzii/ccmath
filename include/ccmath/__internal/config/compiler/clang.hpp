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

/// Clang
#if defined(__clang__) && !defined(__apple_build_version__) && !defined(_MSC_VER) && !defined(__INTEL_LLVM_COMPILER) && !defined(__aocc__) &&                  \
	!defined(__CUDA__) && !defined(__HIP__) && !defined(__NVCOMPILER) && !defined(__NVCOMPILER_LLVM__) && !defined(__EMSCRIPTEN__)
	#define CCMATH_COMPILER_CLANG
	#define CCMATH_COMPILER_CLANG_VER		((__clang_major__ * 10000) + (__clang_minor__ * 100) + __clang_patchlevel__)
	#define CCMATH_COMPILER_CLANG_VER_MAJOR __clang_major__
	#define CCMATH_COMPILER_CLANG_VER_MINOR __clang_minor__
	#define CCMATH_COMPILER_CLANG_VER_PATCH __clang_patchlevel__
#endif

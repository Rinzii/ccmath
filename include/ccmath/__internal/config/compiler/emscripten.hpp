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

#if defined(__EMSCRIPTEN__)
	#define CCMATH_COMPILER_EMSCRIPTEN
	#if __has_include(<emscripten/version.h>)
		#include <emscripten/version.h>
		#define CCMATH_COMPILER_EMSCRIPTEN_VER		 (__EMSCRIPTEN_major__ * 10000 + __EMSCRIPTEN_minor__ * 100 + __EMSCRIPTEN_tiny__)
		#define CCMATH_COMPILER_EMSCRIPTEN_VER_MAJOR __EMSCRIPTEN_major__
		#define CCMATH_COMPILER_EMSCRIPTEN_VER_MINOR __EMSCRIPTEN_minor__
		#define CCMATH_COMPILER_EMSCRIPTEN_VER_PATCH __EMSCRIPTEN_tiny__
	#endif
#endif

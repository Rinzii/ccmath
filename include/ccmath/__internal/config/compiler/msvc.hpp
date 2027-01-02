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

/// MSVC
#if defined(_MSC_VER) && !defined(__clang__) && !defined(__EDG__) && !defined(__CUDACC__)
	#define CCMATH_COMPILER_MSVC
	#define CCMATH_COMPILER_MSVC_VER _MSC_VER
#endif

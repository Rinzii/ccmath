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

#include "../abi.hpp"

#ifdef __aocc__
	#define CCMATH_COMPILER_AMD_AOCC
	#define CCMATH_COMPILER_AMD_AOCC_VER	   (__aocc_major__ * 10000 + __aocc_minor__ * 100 + __aocc_patchlevel__)
	#define CCMATH_COMPILER_AMD_AOCC_VER_MAJOR __aocc_major__
	#define CCMATH_COMPILER_AMD_AOCC_VER_MINOR __aocc_minor__
	#define CCMATH_COMPILER_AMD_AOCC_VER_PATCH __aocc_patchlevel__
#endif

CCM_BEGIN_INTERNAL_NAMESPACE

	namespace platform
	{
#ifdef CCMATH_COMPILER_AMD_AOCC
		inline constexpr bool is_amd_aocc = true;
#elif defined(__clang__) && defined(__VERSION__)
		inline constexpr bool is_amd_aocc = __builtin_strncmp(__VERSION__, "AMD Clang ", sizeof("AMD Clang ") - 1) == 0;
#else
		inline constexpr bool is_amd_aocc = false;
#endif
	} // namespace platform

CCM_END_INTERNAL_NAMESPACE

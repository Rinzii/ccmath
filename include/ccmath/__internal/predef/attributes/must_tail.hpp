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

// Place before a return statement. Without compiler support the call is not guaranteed to be a tail call.
#if !defined(CCM_ATTR_MUST_TAIL) && defined(__has_cpp_attribute)
	#if __has_cpp_attribute(gnu::musttail)
		#define CCM_ATTR_MUST_TAIL [[gnu::musttail]]
	#elif __has_cpp_attribute(clang::musttail)
		#define CCM_ATTR_MUST_TAIL [[clang::musttail]]
	// MSVC also advertises musttail on x86. Native ARM64 support starts with Build Tools 14.52.
	#elif __has_cpp_attribute(msvc::musttail) && !defined(_M_ARM64EC) && (defined(_M_X64) || (defined(_M_ARM64) && _MSC_VER >= 1952))
		#define CCM_ATTR_MUST_TAIL [[msvc::musttail]]
	#endif
#endif

#ifndef CCM_ATTR_MUST_TAIL
	#define CCM_ATTR_MUST_TAIL
#endif

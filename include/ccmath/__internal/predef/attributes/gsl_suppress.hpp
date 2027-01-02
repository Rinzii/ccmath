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

#if !defined(CCM_SUPPRESS) && defined(__has_cpp_attribute)
	#if __has_cpp_attribute(gsl::suppress)
		#define CCM_SUPPRESS(tag) [[gsl::suppress(tag)]]
	#endif
#endif

#ifndef CCM_SUPPRESS
	#define CCM_SUPPRESS(tag)
#endif

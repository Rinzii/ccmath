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

#include "ccmath/__internal/predef/versioning/version_encode.hpp"

#ifdef CCM_GCC_VERSION
	#undef CCM_GCC_VERSION
#endif
#if defined(__GNUC__) && defined(__GNUC_PATCHLEVEL__)
	#define CCM_GCC_VERSION CCM_VERSION_ENCODE(__GNUC__, __GNUC_MINOR__, __GNUC_PATCHLEVEL__)
#elif defined(__GNUC__)
	#define CCM_GCC_VERSION CCM_VERSION_ENCODE(__GNUC__, __GNUC_MINOR__, 0)
#endif

#ifdef CCM_GCC_VERSION_CHECK
	#undef CCM_GCC_VERSION_CHECK
#endif
#ifdef CCM_GCC_VERSION
	#define CCM_GCC_VERSION_CHECK(major, minor, patch) (CCM_GCC_VERSION >= CCM_VERSION_ENCODE(major, minor, patch))
#else
	#define CCM_GCC_VERSION_CHECK(major, minor, patch) (0)
#endif

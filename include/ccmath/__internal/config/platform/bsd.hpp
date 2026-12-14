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

#include "freebsd.hpp"
#include "netbsd.hpp"
#include "openbsd.hpp"

#if defined(CCM_TARGET_PLATFORM_FREEBSD) || defined(CCM_TARGET_PLATFORM_NETBSD) || defined(CCM_TARGET_PLATFORM_OPENBSD)
	#define CCM_TARGET_PLATFORM_BSD		1
	#define CCM_TARGET_PLATFORM_UNIX	1
	#define CCM_TARGET_PLATFORM_POSIX	1
	#define CCM_TARGET_PLATFORM_DESKTOP 1
#endif

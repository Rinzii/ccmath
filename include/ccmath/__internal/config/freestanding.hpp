/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#pragma once

// Define CCM_CONFIG_FREESTANDING or CCM_CONFIG_HOSTED to override detection.
#if !defined(CCM_CONFIG_FREESTANDING) && !defined(CCM_CONFIG_HOSTED) && defined(__STDC_HOSTED__) && (__STDC_HOSTED__ == 0)
	#define CCM_CONFIG_FREESTANDING 1
#endif

#include "configuration.hpp"

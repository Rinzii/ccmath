/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#pragma once

// Freestanding builds use the C++26 freestanding library subset, excluding
// the SIMD <bitset> test path and MSVC <math.h> backend.
// host_fenv.hpp handles floating-point environment support separately.
//
// Define CCM_CONFIG_FREESTANDING or CCM_CONFIG_HOSTED to override detection.
// Both flags are presence-based. CCM_CONFIG_FREESTANDING takes precedence.

#if !defined(CCM_CONFIG_FREESTANDING) && !defined(CCM_CONFIG_HOSTED) && defined(__STDC_HOSTED__) && (__STDC_HOSTED__ == 0)
	#define CCM_CONFIG_FREESTANDING 1
#endif

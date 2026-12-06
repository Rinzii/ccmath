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

#include "ccmath/__internal/support/is_constant_evaluated.hpp"

// The generic kernels can skip errno only when they can distinguish constant evaluation from a runtime call.
#if !defined(CCM_CONFIG_DISABLE_PERMISSIVE_ERRNO_CONSTANTS) && defined(CCMATH_HAS_BUILTIN_IS_CONSTANT_EVALUATED)
	#define CCMATH_HAS_PERMISSIVE_ERRNO_CONSTANTS
#endif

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

#include "ccmath/__internal/predef/expects_bool_condition.hpp"

#ifndef CCM_UNLIKELY
	#define CCM_UNLIKELY(x) ccm::_internal::predef::internal::expects_bool_condition((x), false)
#endif // CCM_UNLIKELY

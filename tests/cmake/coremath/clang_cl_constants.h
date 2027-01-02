// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#pragma once

#include <math.h>

// Under /fp:strict the SDK's 1e300 conversion gives FLT_MAX when rounding down or toward zero.
#undef INFINITY
#define INFINITY (__builtin_inff())

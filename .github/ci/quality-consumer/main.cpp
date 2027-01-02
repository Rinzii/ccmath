/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include <ccmath/ccmath.hpp>

#if defined(CCMATH_EXPECT_DEFAULT) && (defined(CCMATH_TARGET_AVX2) || defined(CCMATH_TARGET_SSE2))
	#error "The default CCMath dependency must inherit the consumer CPU target"
#endif

#ifdef CCMATH_TEST_CXX17
static_assert(__cplusplus == 201703L);
#endif

static_assert(ccm::fabs(-1.0) == 1.0);

int main()
{
	constexpr auto value = ccm::sin(0.5);
#ifdef CCM_CONFIG_DETERMINISTIC
	// If the compiler contracts x * y + z, both expressions give us -2^-60.
	volatile double x = 1.0 + 0x1p-30;
	volatile double y = 1.0 - 0x1p-30;
	volatile double z = -1.0;
	if (x * y + z != 0 || ccm::fma(x, y, z) != -0x1p-60)
	{
		return 2;
	}
#endif
	return value > 0.0 ? 0 : 1;
}

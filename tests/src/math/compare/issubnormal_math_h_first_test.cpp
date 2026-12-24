/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

// C23 and glibc define issubnormal as a function-like macro in <math.h>. This file includes <math.h> before
// CCMath, and the next file includes it after. Both call (ccm::issubnormal)(x), which the macro cannot expand.
// If the C library has no such macro, a stand-in takes its place so the check runs on every platform.

// Keep this order fixed and do not let the formatter sort it.
// clang-format off
#include <math.h> // NOLINT(modernize-deprecated-headers): the C header defines the macro under test.

#ifdef issubnormal
	#define CCMATH_TEST_SYSTEM_ISSUBNORMAL_MACRO 1
#else
	#define CCMATH_TEST_SYSTEM_ISSUBNORMAL_MACRO 0
	#define issubnormal(x) 42
#endif

#include <ccmath/math/compare.hpp>
// clang-format on

#include <gtest/gtest.h>

#include <limits>

#ifndef issubnormal
	#error "Including CCMath must leave the issubnormal macro defined."
#endif

TEST(CcmathCompareTests, IsSubnormalWithMathHeaderFirst)
{
	static_assert((ccm::issubnormal)(std::numeric_limits<float>::denorm_min()));
	static_assert((ccm::issubnormal)(std::numeric_limits<double>::denorm_min()));
	static_assert(!(ccm::issubnormal)(std::numeric_limits<double>::min()));
	static_assert(!(ccm::issubnormal)(0));

#if !CCMATH_TEST_SYSTEM_ISSUBNORMAL_MACRO
	// CCMath left the stand-in macro unchanged.
	static_assert(issubnormal(0) == 42);
#endif

	const volatile float narrow_sink  = std::numeric_limits<float>::denorm_min();
	const volatile double double_sink = std::numeric_limits<double>::min();
	const float narrow				  = narrow_sink;
	const double wide				  = double_sink;
	EXPECT_TRUE((ccm::issubnormal)(narrow));
	EXPECT_FALSE((ccm::issubnormal)(wide));
}

/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

// The counterpart of issubnormal_math_h_first_test.cpp: CCMath comes first, then <math.h> may define the macro.
// If the C library has no such macro, a stand-in takes its place so the check runs on every platform.

// Keep this order fixed and do not let the formatter sort it.
// clang-format off
#include <ccmath/ccmath.hpp>

#include <math.h> // NOLINT(modernize-deprecated-headers): the C header defines the macro under test.

#ifdef issubnormal
	#define CCMATH_TEST_SYSTEM_ISSUBNORMAL_MACRO 1
#else
	#define CCMATH_TEST_SYSTEM_ISSUBNORMAL_MACRO 0
	#define issubnormal(x) 42
#endif
// clang-format on

#include <gtest/gtest.h>

#include <limits>

TEST(CcmathCompareTests, IsSubnormalWithMathHeaderLast)
{
	static_assert((ccm::issubnormal)(std::numeric_limits<float>::denorm_min()));
	static_assert((ccm::issubnormal)(std::numeric_limits<double>::denorm_min()));
	static_assert(!(ccm::issubnormal)(std::numeric_limits<float>::min()));
	static_assert(!(ccm::issubnormal)(0U));

#if !CCMATH_TEST_SYSTEM_ISSUBNORMAL_MACRO
	static_assert(issubnormal(0) == 42);
#endif

	const volatile double wide_sink	 = std::numeric_limits<double>::denorm_min();
	const volatile float narrow_sink = std::numeric_limits<float>::min();
	const double wide				 = wide_sink;
	const float narrow				 = narrow_sink;
	EXPECT_TRUE((ccm::issubnormal)(wide));
	EXPECT_FALSE((ccm::issubnormal)(narrow));
}

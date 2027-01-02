/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include <gtest/gtest.h>

#include <ccmath/ccmath.hpp>

#include <cmath>
#include <limits>

TEST(CcmathCompareTests, Fpclassify)
{
	// Test that fpclassify is static_assert-able
	// No implementation should be lower than -100.
	// Since we are only testing that fpclassify is static_assert-able, we don't need to test the value it returns.
	static_assert(ccm::fpclassify(1.0) > -100, "fpclassify has failed testing that it is static_assert-able!");

#ifdef CCM_CONFIG_DETERMINISTIC
	static_assert(ccm::fp_nan == 0);
	static_assert(ccm::fp_infinite == 1);
	static_assert(ccm::fp_zero == 2);
	static_assert(ccm::fp_subnormal == 3);
	static_assert(ccm::fp_normal == 4);
#else
	static_assert(ccm::fp_nan == FP_NAN);
	static_assert(ccm::fp_infinite == FP_INFINITE);
	static_assert(ccm::fp_zero == FP_ZERO);
	static_assert(ccm::fp_subnormal == FP_SUBNORMAL);
	static_assert(ccm::fp_normal == FP_NORMAL);
#endif

	static_assert(ccm::fpclassify(0) == ccm::fp_zero);
	static_assert(ccm::fpclassify(-1) == ccm::fp_normal);
	static_assert(ccm::fpclassify(std::numeric_limits<unsigned long long>::max()) == ccm::fp_normal);
	static_assert(ccm::fpclassify(std::numeric_limits<double>::quiet_NaN()) == ccm::fp_nan);
	static_assert(ccm::fpclassify(std::numeric_limits<double>::infinity()) == ccm::fp_infinite);
	static_assert(ccm::fpclassify(std::numeric_limits<double>::denorm_min()) == ccm::fp_subnormal);

	EXPECT_EQ(ccm::fpclassify(1.0), ccm::fp_normal);
	EXPECT_EQ(ccm::fpclassify(0.0), ccm::fp_zero);
	EXPECT_EQ(ccm::fpclassify(-1.0), ccm::fp_normal);
	EXPECT_EQ(ccm::fpclassify(std::numeric_limits<double>::infinity()), ccm::fp_infinite);
	EXPECT_EQ(ccm::fpclassify(-std::numeric_limits<double>::infinity()), ccm::fp_infinite);
	EXPECT_EQ(ccm::fpclassify(std::numeric_limits<double>::quiet_NaN()), ccm::fp_nan);
	EXPECT_EQ(ccm::fpclassify(std::numeric_limits<double>::signaling_NaN()), ccm::fp_nan);
	EXPECT_EQ(ccm::fpclassify(std::numeric_limits<double>::denorm_min()), ccm::fp_subnormal);
	EXPECT_EQ(ccm::fpclassify(std::numeric_limits<double>::min()), ccm::fp_normal);
	EXPECT_EQ(ccm::fpclassify(std::numeric_limits<double>::max()), ccm::fp_normal);
	EXPECT_EQ(ccm::fpclassify(std::numeric_limits<double>::epsilon()), ccm::fp_normal);
	EXPECT_EQ(ccm::fpclassify(std::numeric_limits<double>::round_error()), ccm::fp_normal);

	static_assert(ccm::fpclassify(-0.0F) == ccm::fp_zero);
	static_assert(ccm::fpclassify(-std::numeric_limits<float>::denorm_min()) == ccm::fp_subnormal);
	static_assert(ccm::fpclassify(-std::numeric_limits<long double>::min()) == ccm::fp_normal);
	static_assert(ccm::fpclassify(-std::numeric_limits<long double>::infinity()) == ccm::fp_infinite);
	static_assert(ccm::fpclassify(std::numeric_limits<long double>::quiet_NaN()) == ccm::fp_nan);
}

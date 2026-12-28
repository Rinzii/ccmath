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

TEST(CcmathCompareTests, IsLessGreater)
{
	// Test that islessgreater is static_assert-able
	static_assert(ccm::islessgreater(1.0, 0.0) == true, "islessgreater has failed testing that it is static_assert-able!");
	static_assert(ccm::islessgreater(1, 2));
	static_assert(ccm::islessgreater(16777217, 16777216.0F));
	static_assert(!ccm::islessgreater(std::numeric_limits<double>::quiet_NaN(), 1));

	EXPECT_EQ(ccm::islessgreater(1.0, 1.0), std::islessgreater(1.0, 1.0));
	EXPECT_EQ(ccm::islessgreater(1.0, 0.0), std::islessgreater(1.0, 0.0));
	EXPECT_EQ(ccm::islessgreater(0.0, 1.0), std::islessgreater(0.0, 1.0));
	EXPECT_EQ(ccm::islessgreater(0.0, 0.0), std::islessgreater(0.0, 0.0));
	EXPECT_EQ(ccm::islessgreater(-1.0, 0.0), std::islessgreater(-1.0, 0.0));
	EXPECT_EQ(ccm::islessgreater(0.0, -1.0), std::islessgreater(0.0, -1.0));
	EXPECT_EQ(ccm::islessgreater(-1.0, -1.0), std::islessgreater(-1.0, -1.0));
}

TEST(CcmathCompareTests, IsLessGreaterLongDouble)
{
	// Keep both operands live when a target uses software binary128.
	volatile long double x = 0.5L;
	volatile long double y = 2.0L;
	volatile long double z = 0.0L;
	volatile long double q = std::numeric_limits<long double>::quiet_NaN();
	EXPECT_TRUE(ccm::islessgreater(x, y));
	EXPECT_TRUE(ccm::islessgreater(y, x));
	EXPECT_FALSE(ccm::islessgreater(x, x));
	EXPECT_FALSE(ccm::islessgreater(z, -z));
	EXPECT_FALSE(ccm::islessgreater(x, q));
	EXPECT_FALSE(ccm::islessgreater(q, y));
}

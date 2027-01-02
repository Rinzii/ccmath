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

TEST(CcmathCompareTests, IsLess)
{
	// Test that isless is static_assert-able
	static_assert(ccm::isless(1.0, 0.0) == false, "isless has failed testing that it is static_assert-able!");
	static_assert(ccm::isless(1, 2));
	static_assert(ccm::isless(16777216.0F, 16777217));
	static_assert(!ccm::isless(std::numeric_limits<double>::quiet_NaN(), 1));

	EXPECT_EQ(ccm::isless(1.0, 1.0), std::isless(1.0, 1.0));
	EXPECT_EQ(ccm::isless(1.0, 0.0), std::isless(1.0, 0.0));
	EXPECT_EQ(ccm::isless(0.0, 1.0), std::isless(0.0, 1.0));
	EXPECT_EQ(ccm::isless(0.0, 0.0), std::isless(0.0, 0.0));
	EXPECT_EQ(ccm::isless(-1.0, 0.0), std::isless(-1.0, 0.0));
	EXPECT_EQ(ccm::isless(0.0, -1.0), std::isless(0.0, -1.0));
	EXPECT_EQ(ccm::isless(-1.0, -1.0), std::isless(-1.0, -1.0));
}

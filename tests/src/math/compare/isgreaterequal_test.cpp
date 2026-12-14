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

TEST(CcmathCompareTests, IsGreaterEqual)
{
	// Test that isgreaterequal is static_assert-able
	static_assert(ccm::isgreaterequal(1.0, 0.0) == true, "isgreaterequal has failed testing that it is static_assert-able!");
	static_assert(ccm::isgreaterequal(1, 1));
	static_assert(!ccm::isgreaterequal(16777216.0F, 16777217));
	static_assert(!ccm::isgreaterequal(std::numeric_limits<double>::quiet_NaN(), 1));

	EXPECT_EQ(ccm::isgreaterequal(1.0, 1.0), std::isgreaterequal(1.0, 1.0));
	EXPECT_EQ(ccm::isgreaterequal(1.0, 0.0), std::isgreaterequal(1.0, 0.0));
	EXPECT_EQ(ccm::isgreaterequal(0.0, 1.0), std::isgreaterequal(0.0, 1.0));
	EXPECT_EQ(ccm::isgreaterequal(0.0, 0.0), std::isgreaterequal(0.0, 0.0));
	EXPECT_EQ(ccm::isgreaterequal(-1.0, 0.0), std::isgreaterequal(-1.0, 0.0));
	EXPECT_EQ(ccm::isgreaterequal(0.0, -1.0), std::isgreaterequal(0.0, -1.0));
	EXPECT_EQ(ccm::isgreaterequal(-1.0, -1.0), std::isgreaterequal(-1.0, -1.0));
}

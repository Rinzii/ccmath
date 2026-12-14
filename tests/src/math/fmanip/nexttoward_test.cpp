/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "ccmath/ccmath.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <limits>

TEST(CcmathFmanipTests, Nexttoward)
{
	EXPECT_EQ(ccm::nexttoward(1.0, 2.0), std::nexttoward(1.0, 2.0));
}

TEST(CcmathFmanipTests, NexttowardInteger)
{
	static_assert(ccm::nexttoward(1, 2.0L) == 1.0 + std::numeric_limits<double>::epsilon());

	EXPECT_EQ(ccm::nexttoward(1, 0.0L), std::nexttoward(1.0, 0.0L));
	EXPECT_TRUE(std::signbit(ccm::nexttoward(0, -0.0L)));
}

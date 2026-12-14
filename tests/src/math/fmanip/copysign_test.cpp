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
#include "utils/std_compare.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <limits>
#include <type_traits>

TEST(CcmathFmanipTests, Copysign)
{
	ccm::test::ExpectSameAsStd(ccm::copysign(1.0, +2.0), std::copysign(1.0, +2.0));
	ccm::test::ExpectSameAsStd(ccm::copysign(1.0, -2.0), std::copysign(1.0, -2.0));
	ccm::test::ExpectSameAsStd(ccm::copysign(std::numeric_limits<double>::infinity(), -2.0), std::copysign(std::numeric_limits<double>::infinity(), -2.0));
	ccm::test::ExpectFpEq(ccm::copysign(std::numeric_limits<double>::quiet_NaN(), -2.0), std::copysign(std::numeric_limits<double>::quiet_NaN(), -2.0));
}

TEST(CcmathFmanipTests, CopysignPromotesBothArguments)
{
	static_assert(std::is_same_v<decltype(ccm::copysign(1.0F, -1.0F)), float>);
	static_assert(std::is_same_v<decltype(ccm::copysign(1.0F, -1)), double>);
	static_assert(std::is_same_v<decltype(ccm::copysign(3, -1.0L)), long double>);
	static_assert(ccm::copysign(5U, -1) == -5.0);

	EXPECT_EQ(ccm::copysign(16777217, -0.0F), -16777217.0);
	EXPECT_TRUE(std::signbit(ccm::copysign(0, -0.0L)));
}

TEST(CcmathFmanipTests, CopysignNaNSign)
{
	constexpr double negative_nan = ccm::copysign(std::numeric_limits<double>::quiet_NaN(), -1.0);
	static_assert(ccm::_internal::gen::copysign_gen(3.0, negative_nan) == -3.0);
	static_assert(ccm::copysign(3.0, negative_nan) == -3.0);

	EXPECT_EQ(ccm::copysign(3.0, negative_nan), -3.0);
	EXPECT_TRUE(std::signbit(ccm::_internal::gen::copysign_gen(0.0, negative_nan)));
	EXPECT_FALSE(std::signbit(ccm::_internal::gen::copysign_gen(negative_nan, 0.0)));
}

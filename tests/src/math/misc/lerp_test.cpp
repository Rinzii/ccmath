/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "utils/std_compare.hpp"

#include <gtest/gtest.h>

#include <ccmath/ccmath.hpp>

#include <cmath>
#include <limits>
#include <type_traits>

TEST(CcmathBasicTests, LerpStaticAssert)
{
	static_assert(ccm::lerp(1, 2, 0.5) == 1.5, "lerp has failed testing that it is static_assert-able!");
	static_assert(std::is_same_v<decltype(ccm::lerp(1.0F, 2, 0.5F)), double>);
	static_assert(ccm::lerp(16777216.0F, 16777218, 0.5F) == 16777217.0);
}

TEST(CcmathBasicTests, LerpFloat)
{
	EXPECT_EQ(ccm::lerp(1.0F, 2.0F, 0.0F), 1.0F);
	EXPECT_EQ(ccm::lerp(1e8F, 1.0F, 1.0F), 1.0F);
	EXPECT_EQ(ccm::lerp(4.0F, 4.0F, 0.5F), 4.0F);
	EXPECT_EQ(ccm::lerp(-2.0F, 4.0F, 1.5F), 7.0F);
	EXPECT_TRUE(std::isnan(ccm::lerp(std::numeric_limits<float>::quiet_NaN(), 0.0F, 3.857427150267069e-39F)));
}

#if defined(__cpp_lib_interpolate)
TEST(CcmathBasicTests, LerpMatchesStd)
{
	const auto std_lerp = [](auto a, auto b, auto t)
	{
		return std::lerp(a, b, t);
	};

	ccm::test::ExpectTernaryMatchesStd(1.0F, 2.0F, 0.0F, ccm::lerp<float>, std_lerp);
	ccm::test::ExpectTernaryMatchesStd(1.0F, 2.0F, 1.0F, ccm::lerp<float>, std_lerp);
	ccm::test::ExpectTernaryMatchesStd(4.0F, 4.0F, 0.5F, ccm::lerp<float>, std_lerp);
	ccm::test::ExpectTernaryMatchesStd(8.457017397928852e37F, 8.457017397928852e37F, 8.457017397928852e37F, ccm::lerp<float>, std_lerp);
	ccm::test::ExpectTernaryMatchesStd(1e8F, 1.0F, 0.5F, ccm::lerp<float>, std_lerp);

	// NOLINTBEGIN
	for (float t = -2.0; t <= 2.0; t += static_cast<float>(0.5))
	{
		// Testing extrapolation
		// Expected values are: -5 -2.5 0 2.5 5 7.5 10 12.5 15
		ccm::test::ExpectTernaryMatchesStd(5.0, 10.0, static_cast<double>(t), ccm::lerp<double>, std_lerp);
	}
	// NOLINTEND
}
#endif

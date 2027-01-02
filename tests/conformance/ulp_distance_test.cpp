/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "utils/ulp_distance.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <limits>

TEST(CcmathUlpDistanceTests, SignedZerosHaveZeroFiniteDistanceButNotBitwiseEquality)
{
	const auto result = ccm::test::ulp::classify_distance(0.0, -0.0);
	EXPECT_EQ(result.kind, ccm::test::ulp::relation::finite);
	EXPECT_EQ(result.distance, 0U);
	EXPECT_TRUE(result.numerically_equal);
	EXPECT_FALSE(result.exact_bitwise_equal);
}

TEST(CcmathUlpDistanceTests, AdjacentFloatValuesAreOneUlpApart)
{
	const float a	  = 1.0F;
	const float b	  = std::nextafter(a, std::numeric_limits<float>::infinity());
	const auto result = ccm::test::ulp::classify_distance(a, b);
	EXPECT_EQ(result.kind, ccm::test::ulp::relation::finite);
	EXPECT_EQ(result.distance, 1U);
}

TEST(CcmathUlpDistanceTests, SubnormalsAreMeasuredOnRawBitOrdering)
{
	const double a	  = std::numeric_limits<double>::denorm_min();
	const double b	  = std::nextafter(a, std::numeric_limits<double>::infinity());
	const auto result = ccm::test::ulp::classify_distance(a, b);
	EXPECT_EQ(result.kind, ccm::test::ulp::relation::finite);
	EXPECT_EQ(result.distance, 1U);
}

TEST(CcmathUlpDistanceTests, LongDoubleBinadeBoundaries)
{
	for (long double boundary : {1.0L, std::numeric_limits<long double>::min()})
	{
		const long double below = std::nextafter(boundary, 0.0L);
		EXPECT_EQ(ccm::test::ulp::distance_or_max(below, boundary), 1U);
		EXPECT_EQ(ccm::test::ulp::distance_or_max(-boundary, -below), 1U);
	}

	const long double smallest = std::numeric_limits<long double>::denorm_min();
	EXPECT_EQ(ccm::test::ulp::distance_or_max(-smallest, smallest), 2U);
}

#ifdef CCM_TYPES_LONG_DOUBLE_IS_FLOAT80
TEST(CcmathUlpDistanceTests, X87PseudoDenormalAliasesHaveZeroDistance)
{
	using Bits		  = ccm::_internal::support::fp::FPBits<long double>;
	const auto normal = Bits::min_normal();
	auto alias		  = normal;
	alias.set_biased_exponent(0);
	EXPECT_EQ(ccm::test::ulp::ordered_bits(alias), ccm::test::ulp::ordered_bits(normal));
}
#endif

TEST(CcmathUlpDistanceTests, SameSignInfinitiesCompareAsZeroDistance)
{
	const auto result = ccm::test::ulp::classify_distance(std::numeric_limits<double>::infinity(), std::numeric_limits<double>::infinity());
	EXPECT_EQ(result.kind, ccm::test::ulp::relation::both_infinity_same_sign);
	EXPECT_EQ(result.distance, 0U);
	EXPECT_TRUE(result.exact_bitwise_equal);
}

TEST(CcmathUlpDistanceTests, NaNMismatchIsNotFoldedIntoNumericDistance)
{
	const auto result = ccm::test::ulp::classify_distance(std::numeric_limits<double>::quiet_NaN(), 1.0);
	EXPECT_EQ(result.kind, ccm::test::ulp::relation::nan_mismatch);
	EXPECT_EQ(ccm::test::ulp::distance_or_max(std::numeric_limits<double>::quiet_NaN(), 1.0), std::numeric_limits<std::uint64_t>::max());
}

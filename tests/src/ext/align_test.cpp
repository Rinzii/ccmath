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

#include <ccmath/ext/align.hpp>

#include <cstddef>
#include <cstdint>
#include <limits>

TEST(CcmathExtAlignTest, Smoke)
{
	static_assert(ccm::ext::align_up<unsigned, 8>(9) == 16);
	static_assert(ccm::ext::align_down<unsigned, 8>(9) == 8);
	static_assert(ccm::ext::align_up<unsigned, 8>(16) == 16);
	static_assert(ccm::ext::align_down<unsigned, 8>(16) == 16);

	EXPECT_EQ((ccm::ext::align_up<std::size_t, 4>(5)), 8U);
	EXPECT_EQ((ccm::ext::align_down<std::size_t, 4>(7)), 4U);
}

TEST(CcmathExtAlignTest, NegativeValues)
{
	static_assert(ccm::ext::align_up<int, 8>(-9) == -8);
	static_assert(ccm::ext::align_down<int, 8>(-9) == -16);
	static_assert(ccm::ext::align_up<int, 8>(-8) == -8);

	constexpr int imin = std::numeric_limits<int>::min();
	static_assert(ccm::ext::align_down<int, 16>(imin + 3) == imin);
	EXPECT_EQ((ccm::ext::align_up<int, 16>(imin + 3)), imin + 16);
}

TEST(CcmathExtAlignTest, AlignUpKeepsTheLargestAlignedValue)
{
	constexpr int imax = std::numeric_limits<int>::max();
	static_assert(ccm::ext::align_up<int, 16>(imax - 15) == imax - 15);
	static_assert(ccm::ext::align_up<int, 16>(imax - 16) == imax - 15);

	constexpr unsigned umax = std::numeric_limits<unsigned>::max();
	static_assert(ccm::ext::align_up<unsigned, 16>(umax - 15) == umax - 15);
	EXPECT_EQ((ccm::ext::align_up<unsigned, 16>(umax - 16)), umax - 15);
}

TEST(CcmathExtAlignTest, AlignUpReturnsZeroWhenNoMultipleIsRepresentable)
{
	volatile int signed_value = std::numeric_limits<int>::max() - 3;
	EXPECT_EQ((ccm::ext::align_up<int, 16>(signed_value)), 0);

	volatile unsigned unsigned_value = std::numeric_limits<unsigned>::max() - 3;
	EXPECT_EQ((ccm::ext::align_up<unsigned, 16>(unsigned_value)), 0U);

	volatile std::size_t size_value = std::numeric_limits<std::size_t>::max() - 100;
	EXPECT_EQ((ccm::ext::align_up<std::size_t, 4096>(size_value)), 0U);

	volatile std::uint8_t narrow_value = 250;
	EXPECT_EQ((ccm::ext::align_up<std::uint8_t, 16>(narrow_value)), 0);

	static_assert(ccm::ext::align_up<int, 16>(std::numeric_limits<int>::max() - 3) == 0);
	static_assert(ccm::ext::align_up<int, 16>(std::numeric_limits<int>::max() - 14) == 0);
	static_assert(ccm::ext::align_up<unsigned, 16>(std::numeric_limits<unsigned>::max()) == 0);
}

TEST(CcmathExtAlignTest, AlignmentAtTheTopOfTheType)
{
	volatile std::int8_t positive = 5;
	volatile std::int8_t negative = -5;
	volatile std::int8_t minimum  = std::numeric_limits<std::int8_t>::min();
	EXPECT_EQ((ccm::ext::align_up<std::int8_t, 128>(positive)), 0);
	EXPECT_EQ((ccm::ext::align_up<std::int8_t, 128>(negative)), 0);
	EXPECT_EQ((ccm::ext::align_up<std::int8_t, 128>(minimum)), minimum);
	EXPECT_EQ((ccm::ext::align_down<std::int8_t, 128>(negative)), minimum);
	EXPECT_EQ((ccm::ext::align_down<std::int8_t, 128>(positive)), 0);

	volatile std::uint8_t zero	  = 0;
	volatile std::uint8_t nonzero = 1;
	EXPECT_EQ((ccm::ext::align_up<std::uint8_t, 256>(zero)), 0);
	EXPECT_EQ((ccm::ext::align_up<std::uint8_t, 256>(nonzero)), 0);
	EXPECT_EQ((ccm::ext::align_down<std::uint8_t, 256>(nonzero)), 0);
}

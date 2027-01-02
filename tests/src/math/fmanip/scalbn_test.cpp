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
#include <cstddef>
#include <limits>

TEST(CcmathFmanipTests, ScalbnIntegralExponents)
{
	static_assert(ccm::scalbn(1.5, std::size_t{3}) == 12.0);
	static_assert(ccm::scalbn(3, 1U) == 6.0);
	static_assert(ccm::scalbn(3, -1LL) == 1.5);
	static_assert(ccm::scalbnf(1.5F, 3U) == 12.0F);
	static_assert(ccm::scalbnl(1.5L, -2LL) == 0.375L);

	constexpr double (*by_int)(double, int) noexcept   = ccm::scalbn;
	constexpr double (*by_long)(double, long) noexcept = ccm::scalbn;
	static_assert(by_int(1.5, 3) == by_long(1.5, 3L));

	const volatile auto high = std::numeric_limits<unsigned long long>::max();
	const volatile auto low	 = std::numeric_limits<long long>::min();
	EXPECT_EQ(ccm::scalbn(1.0, high), std::numeric_limits<double>::infinity());
	EXPECT_EQ(ccm::scalbnf(1.0F, high), std::numeric_limits<float>::infinity());
	EXPECT_EQ(ccm::scalbnl(1.0L, low), 0.0L);
}

TEST(CcmathFmanipTests, ScalbnDouble)
{
	EXPECT_EQ(ccm::scalbn(7.0, -4), std::scalbn(7.0, -4));
	EXPECT_EQ(ccm::scalbn(1.0, -1074), std::scalbn(1.0, -1074));
	EXPECT_EQ(ccm::scalbn(std::nextafter(1, 0), 1024), std::scalbn(std::nextafter(1, 0), 1024));
	EXPECT_EQ(ccm::scalbn(-0.0, 10), std::scalbn(-0.0, 10));
	EXPECT_EQ(ccm::scalbn(-std::numeric_limits<double>::infinity(), -1), std::scalbn(-std::numeric_limits<double>::infinity(), -1));
	EXPECT_EQ(ccm::scalbn(1.0, 1024), std::scalbn(1.0, 1024));
}

TEST(CcmathFmanipTests, ScalbnFloat)
{
	EXPECT_EQ(ccm::scalbn(7.0F, -4), std::scalbn(7.0F, -4));
	EXPECT_EQ(ccm::scalbn(1.0F, -1074), std::scalbn(1.0F, -1074));
	EXPECT_EQ(ccm::scalbn(std::nextafter(1, 0), 1024), std::scalbn(std::nextafter(1, 0), 1024));
	EXPECT_EQ(ccm::scalbn(-0.0F, 10), std::scalbn(-0.0F, 10));
	EXPECT_EQ(ccm::scalbn(-std::numeric_limits<float>::infinity(), -1), std::scalbn(-std::numeric_limits<float>::infinity(), -1));
	EXPECT_EQ(ccm::scalbn(1.0F, 1024), std::scalbn(1.0F, 1024));
}

TEST(CcmathFmanipTests, ScalbnLongDouble)
{
	using L = std::numeric_limits<long double>;
	static_assert(ccm::scalbn(7.0L, -4) == 0.4375L);
	static_assert(ccm::scalbn(1.0L, L::min_exponent - L::digits) == L::denorm_min());
	static_assert(ccm::scalbn(L::denorm_min(), L::digits - 1) == L::min());
	EXPECT_EQ(ccm::scalbn(L::min(), 1 - L::digits), L::denorm_min());
	EXPECT_EQ(ccm::scalbln(L::max(), 1L - L::max_exponent), 2.0L - L::epsilon());
	EXPECT_TRUE(std::signbit(ccm::scalbn(-0.0L, 10)));
	EXPECT_EQ(ccm::scalbn(7.0L, -4), std::scalbn(7.0L, -4));
	EXPECT_EQ(ccm::scalbn(1.0L, -1074), std::scalbn(1.0L, -1074));
	EXPECT_EQ(ccm::scalbn(std::nextafter(1.0L, 0.0L), 1024), std::scalbn(std::nextafter(1.0L, 0.0L), 1024));
	EXPECT_EQ(ccm::scalbn(-0.0L, 10), std::scalbn(-0.0L, 10));
	EXPECT_EQ(ccm::scalbn(-std::numeric_limits<long double>::infinity(), -1), std::scalbn(-std::numeric_limits<long double>::infinity(), -1));
	EXPECT_EQ(ccm::scalbn(1.0L, 1024), std::scalbn(1.0L, 1024));
}

TEST(CcmathFmanipTests, ScalblnMatchesStd)
{
	EXPECT_EQ(ccm::scalbln(7.0, -4L), std::scalbln(7.0, -4L));
	EXPECT_EQ(ccm::scalblnf(7.0F, -4L), std::scalbln(7.0F, -4L));
	EXPECT_EQ(ccm::scalblnl(7.0L, -4L), std::scalbln(7.0L, -4L));
	EXPECT_EQ(ccm::scalbln(1.0, std::numeric_limits<long>::max()), std::numeric_limits<double>::infinity());
	EXPECT_EQ(ccm::scalbln(1.0, std::numeric_limits<long>::min()), 0.0);
	EXPECT_EQ(ccm::scalblnl(std::numeric_limits<long double>::max(), -1), std::numeric_limits<long double>::max() / 2);
}

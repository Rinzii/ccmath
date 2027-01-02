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
#include <initializer_list>
#include <limits>
#include <type_traits>

constexpr double get_ccm_rem(double x, double y)
{
	int quotient{0};
	double remainder = ccm::remquo(x, y, &quotient);
	return remainder;
}

constexpr int get_ccm_quo(double x, double y)
{
	int quotient{0};
	ccm::remquo(x, y, &quotient); // remainder = 1
	return quotient;
}

double get_std_rem(double x, double y)
{
	int quotient{0};
	double remainder = std::remquo(x, y, &quotient);
	return remainder;
}

template <typename T>
constexpr bool remquo_ties_to_even(T unit)
{
	int quotient = 0;
	if (ccm::remquo(-7 * unit, 2 * unit, &quotient) != unit || quotient != -4)
	{
		return false;
	}

	return ccm::remquo(5 * unit, -2 * unit, &quotient) == unit && quotient == -2;
}

TEST(CcmathBasicTests, RemquoLongDoubleWrapsAtEight)
{
	// Quarter steps cover ties in both directions and a carry through all three quotient bits.
	volatile long double divisor = 1.5L;

	for (int k = 0; k < 128; ++k)
	{
		const int whole	  = k / 4;
		const int tail	  = k % 4;
		const int nearest = whole + (tail > 2 || (tail == 2 && (whole & 1) != 0) ? 1 : 0);

		for (int sx : {-1, 1})
		{
			for (int sy : {-1, 1})
			{
				int q				= 0;
				const long double r = ccm::remquo(sx * (k * 0.375L), sy * divisor, &q);
				EXPECT_EQ(q % 8, sx * sy * (nearest % 8));
				EXPECT_EQ(r, sx * ((k - 4 * nearest) * 0.375L));
				if (r == 0)
				{
					EXPECT_EQ(std::signbit(r), sx < 0);
				}
			}
		}
	}
}

TEST(CcmathBasicTests, RemaindersAtUpperQuotientBounds)
{
	// 2048*y overflows even though both remainders are finite.
	constexpr double high = std::numeric_limits<double>::max();
	constexpr double step = 0x1p+1013;
	static_assert(ccm::fmod(high, step) == step - 0x1p+971);
	static_assert(ccm::remainder(high, step) == -0x1p+971);
	static_assert(get_ccm_rem(high, step) == -0x1p+971);
	static_assert(get_ccm_quo(high, step) == 0);
	volatile double a = high, b = step;
	EXPECT_EQ(ccm::fmod(a, b), step - 0x1p+971);
	EXPECT_EQ(ccm::remainder(a, b), -0x1p+971);
	EXPECT_EQ(get_ccm_rem(a, b), -0x1p+971);
	EXPECT_EQ(get_ccm_quo(a, b), 0);

	// The leading bits overestimate the first quotient by one. The second case needs both numerator words.
	constexpr double next = 0x1.0000000000001p+0;
	static_assert(ccm::fmod(0x1p+31, next) == next - 0x1p-21);
	static_assert(get_ccm_rem(0x1p+31, next) == -0x1p-21);
	static_assert(get_ccm_rem(0x1p+63, next) == 0x1p-41);
	b = next;
	a = 0x1p+31;
	EXPECT_EQ(ccm::fmod(a, b), next - 0x1p-21);
	EXPECT_EQ(ccm::remainder(a, b), -0x1p-21);
	EXPECT_EQ(get_ccm_quo(a, b), 0);
	a = 0x1p+63;
	EXPECT_EQ(ccm::fmod(a, b), 0x1p-41);
	EXPECT_EQ(get_ccm_rem(-a, b), -0x1p-41);
	EXPECT_EQ(get_ccm_quo(-a, b), 0);
}

TEST(CcmathBasicTests, RemquoTiesToEven)
{
	static_assert(remquo_ties_to_even(std::numeric_limits<float>::denorm_min()));
	static_assert(remquo_ties_to_even(std::numeric_limits<double>::denorm_min()));
	static_assert(remquo_ties_to_even(std::numeric_limits<long double>::denorm_min()));

	EXPECT_TRUE(remquo_ties_to_even(1.0F));
	EXPECT_TRUE(remquo_ties_to_even(1.0));
	EXPECT_TRUE(remquo_ties_to_even(1.0L));
}

TEST(CcmathBasicTests, RemquolKeepsLongDoublePrecision)
{
	constexpr long double unit = std::numeric_limits<long double>::epsilon();
	constexpr auto remainder   = []
	{
		int quotient = 0;
		return ccm::remquol(1.0L + unit, 1.0L, &quotient);
	};

	static_assert(remainder() == unit);
	const volatile long double x = 1.0L + unit;
	int quotient{0};
	EXPECT_EQ(ccm::remquol(x, 1.0L, &quotient), unit);
	EXPECT_EQ(quotient, 1);

	EXPECT_EQ(ccm::_internal::impl::remainder_kernel<true>(-x, 1.0L, &quotient), -unit);
	EXPECT_EQ(quotient, -1);
}

TEST(CcmathBasicTests, RemquolLargeQuotient)
{
	const volatile long double x = 0x1p99L;
	int quotient{0};
	EXPECT_EQ(ccm::remquol(x, 5.0L, &quotient), -2.0L);
	EXPECT_EQ(quotient % 8, 2);
	EXPECT_EQ(ccm::remainderl(x, 5.0L), -2.0L);
}

TEST(CcmathBasicTests, Remquo)
{
	// Test that remquo can be uses in a static_assert
	constexpr double sa_x		  = -7.0;
	constexpr double sa_y		  = 2.0;
	constexpr int sa_quotient	  = get_ccm_quo(sa_x, sa_y); // quotient = -4
	constexpr double sa_remainder = get_ccm_rem(sa_x, sa_y); // remainder = 1
	static_assert(sa_quotient == -4, "sa_quotient == -4");
	static_assert(sa_remainder == 1, "sa_quotient == 1");
	static_assert(std::is_same_v<decltype(ccm::remquo(7, 2, nullptr)), double>);
	static_assert(std::is_same_v<decltype(ccm::remquo(7.0F, 2, nullptr)), double>);
	static_assert(std::is_same_v<decltype(ccm::remquo(7, 2.0L, nullptr)), long double>);

	int quotient = 0;
	EXPECT_EQ(ccm::remquo(7, 2, &quotient), -1.0);
	EXPECT_EQ(quotient, 4);
	EXPECT_EQ(ccm::remquo(16777217, 2.0F, &quotient), 1.0);
	EXPECT_EQ(quotient % 8, 0);

	// abs(x / y) well above 2^53 must reduce exactly at compile time. remquo coarse-reduces with
	// ccm::fmod, so this locks in that the exact fmod reduction propagates through remquo.
	static_assert(get_ccm_rem(1e30, 3.0) == 1.0, "remquo(1e30, 3) remainder must be 1");
	static_assert(get_ccm_rem(-1e30, 3.0) == -1.0, "remquo(-1e30, 3) remainder must be -1");

	// Test with positive values
	ccm::test::ExpectRemquoMatchesStd(7.0, 2.0);

	// Test with negative values
	ccm::test::ExpectRemquoMatchesStd(-7.0, 2.0);

	// Test with zero values
	ccm::test::ExpectRemquoMatchesStd(0.0, 2.0);

	// Domain cases: the standard returns a NaN remainder when x is infinite or y is zero, and
	// propagates a NaN argument. The quotient (and the NaN sign) are unspecified in these cases, so only
	// the NaN result is asserted. The earlier version compared quo and signbit here, which is what made
	// it pass locally but fail on other platforms.
	constexpr double inf = std::numeric_limits<double>::infinity();
	constexpr double nan = std::numeric_limits<double>::quiet_NaN();
	EXPECT_TRUE(std::isnan(get_ccm_rem(inf, 2.0)));
	EXPECT_TRUE(std::isnan(get_ccm_rem(-inf, 2.0)));
	EXPECT_TRUE(std::isnan(get_ccm_rem(2.0, 0.0)));
	EXPECT_TRUE(std::isnan(get_ccm_rem(nan, 2.0)));
	EXPECT_TRUE(std::isnan(get_ccm_rem(2.0, nan)));

	// std agrees that these are NaN, confirming the shared contract.
	EXPECT_TRUE(std::isnan(get_std_rem(inf, 2.0)));
	EXPECT_TRUE(std::isnan(get_std_rem(2.0, 0.0)));
}

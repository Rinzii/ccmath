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

TEST(CcmathFmanipTests, FrexpBasic)
{
	int exp{};

	ccm::test::ExpectFrexpMatchesStd(12.0);
	ccm::frexp(12.0, exp);
	EXPECT_EQ(exp, 4);

	ccm::test::ExpectFrexpMatchesStd(-12.0);
	ccm::frexp(-12.0, exp);
	EXPECT_EQ(exp, 4);

	ccm::test::ExpectFrexpMatchesStd(0.0);
	ccm::frexp(0.0, exp);
	EXPECT_EQ(exp, 0);
	ccm::test::ExpectFrexpMatchesStd(-0.0);
	ccm::frexp(-0.0, exp);
	EXPECT_EQ(exp, 0);
}

TEST(CcmathFmanipTests, FrexpPointerOverloadMatchesStd)
{
	int exp{};
	int std_exp{};

	const double ccm_value = ccm::frexp(12.0, &exp);
	const double std_value = std::frexp(12.0, &std_exp);

	EXPECT_EQ(ccm_value, std_value);
	EXPECT_EQ(exp, std_exp);
}

TEST(CcmathFmanipTests, FrexpInteger)
{
	int exp{};
	static_assert(std::is_same_v<decltype(ccm::frexp(12, &exp)), double>);
	static_assert(std::is_same_v<decltype(ccm::frexp(12U, exp)), double>);

	EXPECT_EQ(ccm::frexp(-12, &exp), -0.75);
	EXPECT_EQ(exp, 4);

	EXPECT_EQ(ccm::frexp(1U, exp), 0.5);
	EXPECT_EQ(exp, 1);
}

TEST(CcmathFmanipTests, FrexpFloat)
{
	int exp{};

	ccm::test::ExpectFrexpMatchesStd(3.5F);
	ccm::frexp(3.5F, exp);
	EXPECT_EQ(exp, 2);

	ccm::test::ExpectFrexpMatchesStd(0.125F);
	ccm::frexp(0.125F, exp);
	EXPECT_EQ(exp, -2);
}

TEST(CcmathFmanipTests, FrexpSpecialValues)
{
	ccm::test::ExpectFrexpMatchesStd(std::numeric_limits<double>::quiet_NaN());
	ccm::test::ExpectFrexpMatchesStd(std::numeric_limits<double>::infinity());
	ccm::test::ExpectFrexpMatchesStd(-std::numeric_limits<double>::infinity());
}

TEST(CcmathFmanipTests, FrexpSubnormal)
{
	int exp{};
	int std_exp{};

	const double x = std::numeric_limits<double>::denorm_min();
	ccm::test::ExpectSameAsStd(ccm::frexp(x, exp), std::frexp(x, &std_exp));
	EXPECT_EQ(exp, std_exp);
}

TEST(CcmathFmanipTests, SubnormalExponentAndFraction)
{
	const auto check = [](auto one)
	{
		using T				 = decltype(one);
		using Limits		 = std::numeric_limits<T>;
		constexpr int lowest = Limits::min_exponent - Limits::digits;

		// Check the first and last subnormal with each leading-bit position.
		for (int exponent = lowest; exponent < Limits::min_exponent - 1; ++exponent)
		{
			const T first = std::ldexp(one, exponent);
			const T last  = std::nextafter(first + first, T{0});

			for (const T value : {first, -first, last, -last})
			{
				volatile T input = value;
				int exp{};
				int reference_exp{};
				const T reference = std::frexp(value, &reference_exp);
				EXPECT_EQ(ccm::frexp(input, exp), reference);
				EXPECT_EQ(exp, reference_exp);
				EXPECT_EQ(exp, exponent + 1);
				EXPECT_EQ(ccm::ilogb(input), exponent);
				EXPECT_EQ(ccm::logb(input), static_cast<T>(exponent));
			}
		}
	};

	check(1.0F);
	check(1.0);
	check(1.0L);
}

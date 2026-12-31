/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "ccmath/__internal/math/fmanip/ldexp_impl.hpp"
#include "ccmath/ccmath.hpp"
#include "utils/fenv_fixture.hpp"
#include "utils/std_compare.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <limits>

// NOLINTBEGIN

template <typename T>
class CcmathFmanipTests : public ::testing::Test
{};

class FPNameGenerator
{
public:
	template <typename T>
	static std::string GetName(float)
	{
		if constexpr (std::is_same_v<T, float>)
		{
			return "float";
		}

		if constexpr (std::is_same_v<T, double>)
		{
			return "double";
		}

		if constexpr (std::is_same_v<T, long double>)
		{
			return "longDouble";
		}
	}
};

using TestTypes = ::testing::Types<float, double, long double>;
TYPED_TEST_SUITE(CcmathFmanipTests, TestTypes, FPNameGenerator);

TYPED_TEST(CcmathFmanipTests, LdexpStaticAssert)
{
#if defined(__clang__) // long double does not really work on static_assert for clang. This is due to how __builtin_bit_cast works on clang.
	if constexpr (!std::is_same_v<long double, TypeParam>)
	{
		static_assert(ccm::ldexp(static_cast<TypeParam>(1.0), 0) == ccm::ldexp(static_cast<TypeParam>(1.0), 0));
	}
#else
	static_assert(ccm::ldexp(static_cast<TypeParam>(1.0), 0) == ccm::ldexp(static_cast<TypeParam>(1.0), 0));
#endif
}

TYPED_TEST(CcmathFmanipTests, LdexpBasic)
{
	ccm::test::ExpectSameAsStd(ccm::ldexp(static_cast<TypeParam>(5.0), 4), std::ldexp(static_cast<TypeParam>(5.0), 4));
	ccm::test::ExpectSameAsStd(ccm::ldexp(static_cast<TypeParam>(-5.0), -4), std::ldexp(static_cast<TypeParam>(-5.0), -4));
	ccm::test::ExpectSameAsStd(ccm::ldexp(static_cast<TypeParam>(0.0), 1), std::ldexp(static_cast<TypeParam>(0.0), 1));
	ccm::test::ExpectSameAsStd(ccm::ldexp(static_cast<TypeParam>(-0.0), 1), std::ldexp(static_cast<TypeParam>(-0.0), 1));
	ccm::test::ExpectSameAsStd(ccm::ldexp(static_cast<TypeParam>(720.32), 22), std::ldexp(static_cast<TypeParam>(720.32), 22));
}

TYPED_TEST(CcmathFmanipTests, LdexpExtremeValues)
{
	ccm::test::ExpectSameAsStd(ccm::ldexp(static_cast<TypeParam>(1), -1074), std::ldexp(static_cast<TypeParam>(1), -1074));
	ccm::test::ExpectSameAsStd(ccm::ldexp(static_cast<TypeParam>(1), 1024), std::ldexp(static_cast<TypeParam>(1), 1024));
	ccm::test::ExpectSameAsStd(ccm::ldexp(std::numeric_limits<TypeParam>::max(), std::numeric_limits<int>::max()),
							   std::ldexp(std::numeric_limits<TypeParam>::max(), std::numeric_limits<int>::max()));
	ccm::test::ExpectSameAsStd(ccm::ldexp(std::numeric_limits<TypeParam>::min(), std::numeric_limits<int>::min()),
							   std::ldexp(std::numeric_limits<TypeParam>::min(), std::numeric_limits<int>::min()));
	ccm::test::ExpectSameAsStd(ccm::ldexp(std::numeric_limits<TypeParam>::min(), std::numeric_limits<int>::max()),
							   std::ldexp(std::numeric_limits<TypeParam>::min(), std::numeric_limits<int>::max()));
	ccm::test::ExpectSameAsStd(ccm::ldexp(std::numeric_limits<TypeParam>::max(), std::numeric_limits<int>::min()),
							   std::ldexp(std::numeric_limits<TypeParam>::max(), std::numeric_limits<int>::min()));
}

TYPED_TEST(CcmathFmanipTests, LdexpSpecialValues)
{
	ccm::test::ExpectSameAsStd(ccm::ldexp(std::numeric_limits<TypeParam>::infinity(), 10), std::ldexp(std::numeric_limits<TypeParam>::infinity(), 10));

	// Test for NaN propagation
	auto ccm_nan = ccm::ldexp(std::numeric_limits<TypeParam>::quiet_NaN(), 10);
	auto std_nan = std::ldexp(std::numeric_limits<TypeParam>::quiet_NaN(), 10);
	ccm::test::ExpectSameAsStd(ccm_nan, std_nan);
}

TYPED_TEST(CcmathFmanipTests, LdexpNormalBoundaries)
{
	using Limits = std::numeric_limits<TypeParam>;
	using ccm::_internal::impl::ldexp_impl;
	constexpr TypeParam low	 = Limits::min() * static_cast<TypeParam>(1.5);
	constexpr TypeParam high = Limits::max() / static_cast<TypeParam>(2);

	for (const int mode : ccm::test::kCcmathRoundingModes)
	{
		const ccm::test::ScopedRoundingMode rounding(mode);
		ASSERT_TRUE(rounding.active());
		volatile TypeParam value = -high;
		EXPECT_EQ(ccm::ldexp(value, 1), -Limits::max());
		EXPECT_EQ(ccm::scalbn(value, 1L), -Limits::max());
		value = -low;
		EXPECT_EQ(ccm::ldexp(value, 1 - Limits::min_exponent), -TypeParam{1.5});
		EXPECT_EQ(ccm::scalbn(value, 1 - Limits::min_exponent), -TypeParam{1.5});
		value = -Limits::min();
		EXPECT_EQ(ccm::ldexp(value, 1 - Limits::digits), -Limits::denorm_min());
		EXPECT_EQ(ccm::scalbn(value, 1 - Limits::digits), -Limits::denorm_min());

		EXPECT_EQ(ldexp_impl(-high, 1), -Limits::max());
		EXPECT_EQ(ldexp_impl(-high, 1ULL), -Limits::max());
		EXPECT_EQ(ldexp_impl(-low, static_cast<signed char>(1)), -low * 2);
		EXPECT_EQ(ldexp_impl(-high, -1LL), -high / 2);
		EXPECT_EQ(ldexp_impl(static_cast<TypeParam>(-1.5), Limits::min_exponent - 1), -low);
		EXPECT_EQ(ldexp_impl(Limits::denorm_min(), Limits::digits - 1), Limits::min());
		EXPECT_EQ(ldexp_impl(-Limits::min(), 1 - Limits::digits), -Limits::denorm_min());
	}
}

TYPED_TEST(CcmathFmanipTests, LdexpRangeRounding)
{
	using Limits = std::numeric_limits<TypeParam>;
	using ccm::_internal::impl::ldexp_impl;

	for (const int mode : ccm::test::kCcmathRoundingModes)
	{
		const ccm::test::ScopedRoundingMode rounding(mode);
		ASSERT_TRUE(rounding.active());

		for (const bool negative : {false, true})
		{
			const TypeParam unit = negative ? -static_cast<TypeParam>(1) : static_cast<TypeParam>(1);
			const bool away		 = mode == (negative ? FE_DOWNWARD : FE_UPWARD);
			const TypeParam tiny = ldexp_impl(unit, Limits::min_exponent - Limits::digits - 1);
			EXPECT_EQ(tiny, away ? std::copysign(Limits::denorm_min(), unit) : static_cast<TypeParam>(0));
			EXPECT_EQ(std::signbit(tiny), negative);

			const TypeParam large = mode == FE_TONEAREST || away ? Limits::infinity() : Limits::max();
			EXPECT_EQ(ldexp_impl(unit, Limits::max_exponent), std::copysign(large, unit));
			EXPECT_EQ(ldexp_impl(unit, std::numeric_limits<unsigned long long>::max()), std::copysign(large, unit));
			EXPECT_EQ(ldexp_impl(unit, std::numeric_limits<long long>::max()), std::copysign(large, unit));
			const auto smallest = ldexp_impl(unit, std::numeric_limits<long long>::min());
			EXPECT_EQ(smallest, tiny);
			EXPECT_EQ(std::signbit(smallest), negative);
		}
	}
}

TYPED_TEST(CcmathFmanipTests, LdexpSubnormalTail)
{
	using Limits = std::numeric_limits<TypeParam>;
	using Bits	 = ccm::_internal::support::fp::FPBits<TypeParam>;
	using ccm::_internal::impl::ldexp_range;
	constexpr int exponent	 = Limits::min_exponent - 2;
	constexpr TypeParam half = Limits::min() / 2;
	constexpr TypeParam tail = Limits::epsilon() / 4;
	constexpr TypeParam step = Limits::denorm_min();

	for (const int mode : ccm::test::kCcmathRoundingModes)
	{
		const ccm::test::ScopedRoundingMode rounding(mode);
		ASSERT_TRUE(rounding.active());

		for (const bool negative : {false, true})
		{
			const TypeParam unit = negative ? TypeParam{-1} : TypeParam{1};
			const bool away		 = mode == (negative ? FE_DOWNWARD : FE_UPWARD);
			const bool nearest	 = mode == FE_TONEAREST;
			const Bits midpoint{unit * (1 + Limits::epsilon())};
			EXPECT_EQ(ldexp_range(midpoint, exponent, tail), unit * (away || nearest ? half + step : half));
			EXPECT_EQ(ldexp_range(midpoint, exponent, -tail), unit * (away ? half + step : half));
			EXPECT_EQ(ldexp_range(Bits{unit}, exponent, -tail), unit * (away || nearest ? half : half - step));
			EXPECT_EQ(ldexp_range(Bits{unit}, exponent, tail), unit * (away ? half + step : half));
		}
	}
}

// NOLINTEND

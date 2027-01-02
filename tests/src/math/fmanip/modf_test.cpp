/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "ccmath/__internal/support/fp/fp_bits.hpp"
#include "ccmath/ccmath.hpp"
#include "ccmath/math/fmanip/__modf/modf_impl.hpp"
#include "utils/fenv_fixture.hpp"
#include "utils/fp_matcher.hpp"
#include "utils/std_compare.hpp"
#include "utils/test_runtime.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <limits>
#include <type_traits>

template <typename T>
void CheckModfRuntime()
{
	using Limits	 = std::numeric_limits<T>;
	const auto check = [](T input, T integer, T fraction, int flags = 0)
	{
		volatile T x = input;
		T whole{};
		ASSERT_TRUE(ccm::test::ClearFenvExceptions());
		volatile T fractional = ccm::modf(x, &whole);
		EXPECT_EQ(ccm::test::CurrentFenvExceptions() & (FE_INVALID | FE_INEXACT), flags);
		ccm::test::ExpectFpEq<T>(fractional, fraction);
		ccm::test::ExpectFpEq(whole, integer);
	};

	check(-T{0}, -T{0}, -T{0});
	check(-Limits::denorm_min(), -T{0}, -Limits::denorm_min());
	check(-T{1.5}, -T{1}, -T{0.5});
	check(T{2}, T{2}, T{0});
	check(-T{2}, -T{2}, -T{0});
	check(-Limits::max(), -Limits::max(), -T{0});
	check(Limits::infinity(), Limits::infinity(), T{0});
	check(-Limits::infinity(), -Limits::infinity(), -T{0});
	check(Limits::quiet_NaN(), Limits::quiet_NaN(), Limits::quiet_NaN());

	const T signaling_nan = ccm::test::runtime_signaling_nan<T>();
	ASSERT_TRUE(ccm::_internal::support::fp::FPBits<T>{signaling_nan}.is_signaling_nan());
	check(signaling_nan, Limits::quiet_NaN(), Limits::quiet_NaN(), ccm::test::ReportsFenvExceptions() ? FE_INVALID : 0);
}

TEST(CcmathFmanipTests, ModfPreservesSignsAndExceptions)
{
	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());
	ccm::test::ForEachRoundingMode(
		[](int)
		{
			CheckModfRuntime<float>();
			CheckModfRuntime<double>();
			CheckModfRuntime<long double>();
		});
}

TEST(CcmathFmanipTests, ModfBasic)
{
	double iptr{};

	ccm::test::ExpectModfMatchesStd(3.75);
	ccm::modf(3.75, &iptr);
	EXPECT_DOUBLE_EQ(iptr, 3.0);

	ccm::test::ExpectModfMatchesStd(-3.75);
	ccm::modf(-3.75, &iptr);
	EXPECT_DOUBLE_EQ(iptr, -3.0);
}

TEST(CcmathFmanipTests, ModfGenericKeepsNativePrecision)
{
	constexpr auto fraction = std::numeric_limits<long double>::epsilon();
	long double whole{};
	const auto part = ccm::_internal::impl::modf_impl(1.0L + fraction, &whole);
	EXPECT_EQ(whole, 1.0L);
	EXPECT_EQ(part, fraction);
}

TEST(CcmathFmanipTests, ModfFloat)
{
	float iptr{};

	ccm::test::ExpectModfMatchesStd(2.25F);
	ccm::modf(2.25F, &iptr);
	EXPECT_FLOAT_EQ(iptr, 2.0F);
}

TEST(CcmathFmanipTests, ModfIntegerValue)
{
	double iptr{};

	ccm::test::ExpectModfMatchesStd(4.0);
	ccm::modf(4.0, &iptr);
	EXPECT_DOUBLE_EQ(iptr, 4.0);
	EXPECT_EQ(ccm::modf(4.0, &iptr), 0.0);
	ccm::test::ExpectModfMatchesStd(-4.0);
}

TEST(CcmathFmanipTests, ModfIntegerArgument)
{
	double whole{};
	static_assert(std::is_same_v<decltype(ccm::modf(5U, &whole)), double>);
	const double fraction = ccm::modf(-5, &whole);
	EXPECT_DOUBLE_EQ(whole, -5.0);
	EXPECT_DOUBLE_EQ(fraction, 0.0);
	EXPECT_TRUE(ccm::signbit(fraction));
}

template <typename T, typename Input>
constexpr bool CheckModfConversion(Input x, T integer, T fraction)
{
	T whole{};
	static_assert(std::is_same_v<decltype(ccm::modf(x, &whole)), T>);
	const T part = ccm::modf(x, &whole);
	return whole == integer && part == fraction && ccm::signbit(part) == ccm::signbit(fraction);
}

TEST(CcmathFmanipTests, ModfConvertsToOutputTypeBeforeSplitting)
{
	static_assert(CheckModfConversion(2.5F, 2.0, 0.5));
	static_assert(CheckModfConversion(-2.5F, -2.0L, -0.5L));
	static_assert(CheckModfConversion(0x1.ffffff8p+0, 2.0F, 0.0F));
	static_assert(CheckModfConversion(-2.5, -2.0L, -0.5L));
	static_assert(CheckModfConversion(2.5L, 2.0F, 0.5F));
	static_assert(CheckModfConversion(-2.5L, -2.0, -0.5));
	static_assert(CheckModfConversion(-3, -3.0F, -0.0F));
	static_assert(CheckModfConversion(-3, -3.0L, -0.0L));

	const volatile float input = 2.5F;
	EXPECT_TRUE(CheckModfConversion(input, 2.0, 0.5));

	double whole{};
	constexpr double (*split)(double, double *) noexcept = &ccm::modf;
	EXPECT_EQ(split(input, &whole), 0.5);
	EXPECT_EQ(ccm::modf<double>(input, &whole), 0.5);
}

TEST(CcmathFmanipTests, ModfNarrowsNaNPayloadForBothParts)
{
	using FloatBits	 = ccm::_internal::support::fp::FPBits<float>;
	using DoubleBits = ccm::_internal::support::fp::FPBits<double>;
	using ccm::_internal::types::Sign;
	constexpr auto expected = FloatBits::quiet_nan(Sign::NEG, 0x12345U);
	constexpr auto input	= DoubleBits::quiet_nan(Sign::NEG, (0x12345ULL << (DoubleBits::fraction_length - FloatBits::fraction_length)) | 1U);

	float whole{};
	const auto fraction = ccm::modf(ccm::test::runtime_value(input.get_val()), &whole);
	EXPECT_EQ(FloatBits{whole}.uintval(), expected.uintval());
	EXPECT_EQ(FloatBits{fraction}.uintval(), expected.uintval());
}

TEST(CcmathFmanipTests, ModfSpecialValues)
{
	ccm::test::ExpectModfMatchesStd(std::numeric_limits<double>::quiet_NaN());
	ccm::test::ExpectModfMatchesStd(std::numeric_limits<double>::infinity());
	ccm::test::ExpectModfMatchesStd(0.0);
}

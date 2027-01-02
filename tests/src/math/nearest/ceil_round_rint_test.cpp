/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "ccmath/__internal/support/fp/directional_rounding_utils.hpp"
#include "ccmath/__internal/support/fp/fp_bits.hpp"
#include "ccmath/ccmath.hpp"
#include "utils/fenv_fixture.hpp"
#include "utils/fp_matcher.hpp"
#include "utils/math_samples.hpp"
#include "utils/std_compare.hpp"
#include "utils/test_runtime.hpp"

#include <gtest/gtest.h>

#include <cfenv>
#include <cmath>
#include <limits>
#include <type_traits>
#include <vector>

#ifdef __clang__
	#ifdef __linux__
		#define CLANG_LINUX
	#endif
#endif

namespace
{
	using testing::TestWithParam;
	using testing::ValuesIn;

	template <typename T>
	struct NearestUnaryParams
	{
		T input{};
		T expected{};
	};

	template <typename T, T (*StdFn)(T)>
	const std::vector<NearestUnaryParams<T>> & BasicNearestParams()
	{
		static const std::vector<NearestUnaryParams<T>> params{
			{static_cast<T>(1.0), StdFn(static_cast<T>(1.0))},
			{static_cast<T>(1.5), StdFn(static_cast<T>(1.5))},
			{static_cast<T>(1.9), StdFn(static_cast<T>(1.9))},
			{static_cast<T>(-1.0), StdFn(static_cast<T>(-1.0))},
			{static_cast<T>(-1.5), StdFn(static_cast<T>(-1.5))},
			{static_cast<T>(-1.9), StdFn(static_cast<T>(-1.9))},
			{static_cast<T>(0.0), StdFn(static_cast<T>(0.0))},
			{static_cast<T>(-0.0), StdFn(static_cast<T>(-0.0))},
			{static_cast<T>(0.5), StdFn(static_cast<T>(0.5))},
			{static_cast<T>(-0.5), StdFn(static_cast<T>(-0.5))},
			{static_cast<T>(0.9999999999999999), StdFn(static_cast<T>(0.9999999999999999))},
			{static_cast<T>(-0.9999999999999999), StdFn(static_cast<T>(-0.9999999999999999))},
			{std::numeric_limits<T>::infinity(), StdFn(std::numeric_limits<T>::infinity())},
			{-std::numeric_limits<T>::infinity(), StdFn(-std::numeric_limits<T>::infinity())},
			{std::numeric_limits<T>::denorm_min(), StdFn(std::numeric_limits<T>::denorm_min())},
			{-std::numeric_limits<T>::denorm_min(), StdFn(-std::numeric_limits<T>::denorm_min())},
		};

		return params;
	}

	template <typename T, T (*StdFn)(T), T (*CcmFn)(T)>
	class NearestUnaryTest : public TestWithParam<NearestUnaryParams<T>>
	{};

#define INSTANTIATE_NEAREST_UNARY_TEST(SuiteName, Type, StdFn, CcmFn)                                                                                          \
	class SuiteName##Type##Tests : public NearestUnaryTest<Type, StdFn, CcmFn>                                                                                 \
	{};                                                                                                                                                        \
	INSTANTIATE_TEST_SUITE_P(SuiteName##Type, SuiteName##Type##Tests, ValuesIn(BasicNearestParams<Type, StdFn>()));                                            \
	TEST_P(SuiteName##Type##Tests, MatchesStd)                                                                                                                 \
	{                                                                                                                                                          \
		const auto param = GetParam();                                                                                                                         \
		ccm::test::ExpectSameAsStd(CcmFn(param.input), param.expected);                                                                                        \
	}

	INSTANTIATE_NEAREST_UNARY_TEST(CcmCeil, double, std::ceil, ccm::ceil)
	INSTANTIATE_NEAREST_UNARY_TEST(CcmCeil, float, std::ceil, ccm::ceilf)

	INSTANTIATE_NEAREST_UNARY_TEST(CcmRound, double, std::round, ccm::round)
	INSTANTIATE_NEAREST_UNARY_TEST(CcmRound, float, std::round, ccm::roundf)

	INSTANTIATE_NEAREST_UNARY_TEST(CcmRint, double, std::rint, ccm::rint)
	INSTANTIATE_NEAREST_UNARY_TEST(CcmRint, float, std::rint, ccm::rintf)

#undef INSTANTIATE_NEAREST_UNARY_TEST

	template <typename T, T (*CcmFn)(T), T (*StdFn)(T)>
	void ExpectNearestNanPropagation()
	{
		ccm::test::ExpectUnaryMatchesStd(std::numeric_limits<T>::quiet_NaN(), CcmFn, StdFn);
		ccm::test::ExpectUnaryMatchesStd(-std::numeric_limits<T>::quiet_NaN(), CcmFn, StdFn);
	}

	template <typename T>
	void CheckFixedRoundingBoundaries()
	{
		using Limits			   = std::numeric_limits<T>;
		constexpr T below_half	   = T{0.5} - (Limits::epsilon() / 4);
		constexpr T integral_limit = T{1} / Limits::epsilon();
		const auto check		   = [](T input, T floor, T ceiling, T truncated, T rounded)
		{
			SCOPED_TRACE(input);
			volatile T x = input;
			ccm::test::ExpectFpEq(ccm::floor(x), floor);
			ccm::test::ExpectFpEq(ccm::ceil(x), ceiling);
			ccm::test::ExpectFpEq(ccm::trunc(x), truncated);
			ccm::test::ExpectFpEq(ccm::round(x), rounded);
		};

		check(-T{0}, -T{0}, -T{0}, -T{0}, -T{0});
		check(Limits::denorm_min(), T{0}, T{1}, T{0}, T{0});
		check(-Limits::denorm_min(), -T{1}, -T{0}, -T{0}, -T{0});
		check(below_half, T{0}, T{1}, T{0}, T{0});
		check(-below_half, -T{1}, -T{0}, -T{0}, -T{0});
		check(T{0.5}, T{0}, T{1}, T{0}, T{1});
		check(-T{0.5}, -T{1}, -T{0}, -T{0}, -T{1});
		check(integral_limit - T{0.5}, integral_limit - 1, integral_limit, integral_limit - 1, integral_limit);
		check(-integral_limit + T{0.5}, -integral_limit, -integral_limit + 1, -integral_limit + 1, -integral_limit);
		check(integral_limit, integral_limit, integral_limit, integral_limit, integral_limit);
		check(Limits::max(), Limits::max(), Limits::max(), Limits::max(), Limits::max());
	}

	template <typename T>
	void CheckCurrentRoundingMode(int mode)
	{
		const bool up	   = mode == FE_UPWARD;
		const bool down	   = mode == FE_DOWNWARD;
		const bool nearest = mode == FE_TONEAREST;
		const auto check   = [mode](T input, T expected)
		{
			SCOPED_TRACE(input);
			volatile T x = input;
			ASSERT_TRUE(ccm::test::ClearFenvExceptions());
			volatile T nearby = ccm::nearbyint(x);
			EXPECT_EQ(ccm::test::CurrentFenvExceptions() & FE_INEXACT, 0);
			ccm::test::ExpectFpEq<T>(nearby, expected);

			ASSERT_TRUE(ccm::test::ClearFenvExceptions());
			volatile T generic = ccm::_internal::support::fp::directional_round(x, mode);
			EXPECT_EQ(std::fetestexcept(FE_INEXACT | FE_OVERFLOW), 0);
			ccm::test::ExpectFpEq<T>(generic, expected);
			ccm::test::ExpectFpEq(ccm::rint(x), expected);
		};

		check(-T{0}, -T{0});
		check(std::numeric_limits<T>::denorm_min(), up ? T{1} : T{0});
		check(-std::numeric_limits<T>::denorm_min(), down ? -T{1} : -T{0});
		check(T{0.5}, up ? T{1} : T{0});
		check(-T{0.5}, down ? -T{1} : -T{0});
		check(T{1.5}, up || nearest ? T{2} : T{1});
		check(-T{2.5}, down ? -T{3} : -T{2});
		check(T{3.5}, up || nearest ? T{4} : T{3});
		check(T{0.5} + (std::numeric_limits<T>::epsilon() / 2), up || nearest ? T{1} : T{0});
		check(T{0.5} - (std::numeric_limits<T>::epsilon() / 4), up ? T{1} : T{0});
		constexpr T integral_limit = T{1} / std::numeric_limits<T>::epsilon();
		check(integral_limit - T{0.5}, up || nearest ? integral_limit : integral_limit - 1);
		check(-integral_limit + T{0.5}, down || nearest ? -integral_limit : -integral_limit + 1);
		check(std::numeric_limits<T>::max(), std::numeric_limits<T>::max());

		ccm::test::ExpectFpEq(ccm::rint(T{0.75}), up || nearest ? T{1} : T{0});
		ccm::test::ExpectFpEq(ccm::nearbyint(-T{0.5}), down ? -T{1} : -T{0});
	}

	template <typename T>
	void CheckRoundingSignalingNaN()
	{
		using Bits	= ccm::_internal::support::fp::FPBits<T>;
		using Round = T (*)(T);

		volatile T input = ccm::test::runtime_signaling_nan<T>();
		ASSERT_TRUE(Bits{input}.is_signaling_nan());

		for (const Round fn : {static_cast<Round>(ccm::ceil<T>),
							   static_cast<Round>(ccm::floor<T>),
							   static_cast<Round>(ccm::trunc<T>),
							   static_cast<Round>(ccm::round<T>),
							   static_cast<Round>(ccm::rint<T>),
							   static_cast<Round>(ccm::nearbyint<T>)})
		{
			ASSERT_TRUE(ccm::test::ClearFenvExceptions());

			volatile T rounded = fn(input);
			const int flags	   = ccm::test::CurrentFenvExceptions();
			EXPECT_TRUE(Bits{rounded}.is_quiet_nan());
			EXPECT_EQ(flags & FE_INVALID, ccm::test::ReportsFenvExceptions() ? FE_INVALID : 0);
		}
	}

} // namespace

TEST(CcmathNearestCeilRoundRintTests, RoundingQuietsSignalingNaNs)
{
	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());
	CheckRoundingSignalingNaN<float>();
	CheckRoundingSignalingNaN<double>();
}

TEST(CcmathNearestCeilRoundRintTests, FixedDirectionsIgnoreRoundingMode)
{
	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());
	ccm::test::ForEachRoundingMode(
		[](int)
		{
			CheckFixedRoundingBoundaries<float>();
			CheckFixedRoundingBoundaries<double>();
			CheckFixedRoundingBoundaries<long double>();
		});
}

TEST(CcmathNearestCeilRoundRintTests, RintAndNearbyintFollowRoundingMode)
{
	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());

	for (const int mode : ccm::test::kCcmathRoundingModes)
	{
		SCOPED_TRACE(ccm::test::RoundingModeName(mode));
		const ccm::test::ScopedRoundingMode rounding(mode);
		ASSERT_TRUE(rounding.active());
		CheckCurrentRoundingMode<float>(mode);
		CheckCurrentRoundingMode<double>(mode);
		CheckCurrentRoundingMode<long double>(mode);
	}
}

#if defined(CCM_CONFIG_HAS_FENV) && !defined(CCM_MATH_HAS_ASSUME_ROUND_NEAREST_ONLY)
TEST(CcmathNearestCeilRoundRintTests, SameInputAfterRoundingModeChange)
{
	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());

	volatile double source = 0.75;
	const double x		   = source;
	ASSERT_TRUE(ccm::test::TrySetRoundingMode(FE_DOWNWARD));
	const double rint_down	 = ccm::rint(x);
	const double nearby_down = ccm::nearbyint(x);

	ASSERT_TRUE(ccm::test::TrySetRoundingMode(FE_UPWARD));
	const double rint_up   = ccm::rint(x);
	const double nearby_up = ccm::nearbyint(x);

	EXPECT_EQ(rint_down, 0.0);
	EXPECT_EQ(nearby_down, 0.0);
	EXPECT_EQ(rint_up, 1.0);
	EXPECT_EQ(nearby_up, 1.0);
}

TEST(CcmathNearestCeilRoundRintTests, RepeatedInputsReturnToNearest)
{
	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());

	const auto check = [](auto value)
	{
		using T			  = decltype(value);
		volatile T source = value;
		const T x		  = source;

		for (int mode : {FE_TONEAREST, FE_DOWNWARD, FE_UPWARD, FE_TOWARDZERO, FE_TONEAREST})
		{
			ASSERT_TRUE(ccm::test::TrySetRoundingMode(mode));
			const T expected = mode == FE_UPWARD || mode == FE_TOWARDZERO ? -T{0} : -T{1};
			const T tie		 = mode == FE_DOWNWARD ? -T{1} : -T{0};

			ASSERT_TRUE(ccm::test::ClearFenvExceptions());
			ccm::test::ExpectFpEq(ccm::nearbyint(x), expected);
			ccm::test::ExpectFpEq(ccm::nearbyint(-T{0.5}), tie);
			EXPECT_EQ(ccm::test::CurrentFenvExceptions(), 0);

			ccm::test::ExpectFpEq(ccm::rint(x), expected);
			ccm::test::ExpectFpEq(ccm::rint(-T{0.5}), tie);
		}
	};

	check(-0.75F);
	check(-0.75);
	check(-0.75L);
}
#endif

TEST(CcmathNearestCeilRoundRintTests, CeilNanPropagation)
{
	ExpectNearestNanPropagation<double, ccm::ceil, std::ceil>();
	ExpectNearestNanPropagation<float, ccm::ceilf, std::ceil>();
}

TEST(CcmathNearestCeilRoundRintTests, RoundHalfwayMatchesStd)
{
	for (double input : ccm::test::samples::kNearestHalfwayDouble)
	{
		SCOPED_TRACE(input);
		ccm::test::ExpectUnaryMatchesStd(input, ccm::round<double>, static_cast<double (*)(double)>(std::round));
	}

	for (float input : ccm::test::samples::kNearestHalfwayFloat)
	{
		SCOPED_TRACE(input);
		ccm::test::ExpectUnaryMatchesStd(input, ccm::round<float>, static_cast<float (*)(float)>(std::round));
	}
}

TEST(CcmathNearestCeilRoundRintTests, RintHalfwayMatchesStdDefaultMode)
{
	for (double input : ccm::test::samples::kNearestHalfwayDouble)
	{
		SCOPED_TRACE(input);
		ccm::test::ExpectUnaryMatchesStd(input, ccm::rint<double>, static_cast<double (*)(double)>(std::rint));
	}
}

TEST(CcmathNearestCeilRoundRintTests, CeilLargeNegativeFiniteMatchesStd)
{
	constexpr double input = -std::numeric_limits<double>::max();
	ccm::test::ExpectSameAsStd(ccm::ceil(input), std::ceil(input));
}

TEST(CcmathNearestCeilRoundRintTests, RoundNanPropagation)
{
	ExpectNearestNanPropagation<double, ccm::round, std::round>();
	ExpectNearestNanPropagation<float, ccm::roundf, std::round>();
}

TEST(CcmathNearestCeilRoundRintTests, RintNanPropagation)
{
	ExpectNearestNanPropagation<double, ccm::rint, std::rint>();
	ExpectNearestNanPropagation<float, ccm::rintf, std::rint>();
}

TEST(CcmathNearestCeilRoundRintTests, CeilCompileTime)
{
	static_assert(ccm::ceil(1.5) == 2.0);
	static_assert(ccm::ceil(-1.5) == -1.0);
}

TEST(CcmathNearestCeilRoundRintTests, RoundCompileTime)
{
	static_assert(ccm::round(1.5) == 2.0);
	static_assert(ccm::round(-1.5) == -2.0);
}

TEST(CcmathNearestCeilRoundRintTests, RintCompileTime)
{
	static_assert(ccm::rint(1.5) == 2.0);
	static_assert(ccm::rint(2.0) == 2.0);
}

TEST(CcmathNearestCeilRoundRintTests, CeilIntegralPromotion)
{
	EXPECT_DOUBLE_EQ(ccm::ceil(2), std::ceil(2.0));
	EXPECT_DOUBLE_EQ(ccm::ceil(-2), std::ceil(-2.0));
}

TEST(CcmathNearestCeilRoundRintTests, LongDoubleAliasesHaveStandardSignatures)
{
	static_assert(std::is_same_v<decltype(&ccm::ceill), long double (*)(long double) noexcept>);
	static_assert(std::is_same_v<decltype(&ccm::floorl), long double (*)(long double) noexcept>);
	static_assert(std::is_same_v<decltype(&ccm::roundl), long double (*)(long double) noexcept>);
}

#ifdef CLANG_LINUX
	#undef CLANG_LINUX
#endif

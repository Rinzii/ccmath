/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "utils/fenv_fixture.hpp"
#include "utils/std_compare.hpp"

#include <gtest/gtest.h>

#include <ccmath/ccmath.hpp>

#include <cfenv>
#include <cmath>
#include <limits>
#include <type_traits>

TEST(CcmathBasicTests, LerpStaticAssert)
{
	static_assert(ccm::lerp(1, 2, 0.5) == 1.5, "lerp has failed testing that it is static_assert-able!");
	static_assert(std::is_same_v<decltype(ccm::lerp(1.0F, 2, 0.5F)), double>);
	static_assert(ccm::lerp(16777216.0F, 16777218, 0.5F) == 16777217.0); // Midpoint needs double precision.
	static_assert(ccm::lerp(0, 3, 2) == 6);
	static_assert(ccm::lerp(1, -2, 1.0 / 3) == 0x1p-54); // Double rounds 1/3 down.
	static_assert(ccm::lerp(2.0, 2.0, std::numeric_limits<double>::infinity()) == 2);
	static_assert(ccm::lerp(-0x1p127F, -0x1p24F, -0x1.fffffep-1F) == -std::numeric_limits<float>::max());		// Just inside the overflow midpoint.
	static_assert(ccm::lerp(-0x1p1023, -0x1p53, -0x1.fffffffffffffp-1) == -std::numeric_limits<double>::max()); // Just inside the overflow midpoint.
	static_assert(ccm::lerp(0x1p127F, 0.0F, -0x1.fffffep-1F) == std::numeric_limits<float>::infinity());		// Tie at the overflow midpoint.
	static_assert(ccm::lerp(0x1p1023, 0.0, -0x1.fffffffffffffp-1) == std::numeric_limits<double>::infinity());	// Tie at the overflow midpoint.

	constexpr double start = 2.0;
	static_assert(ccm::lerp<decltype(start)>(start, 4.0, 0.5) == 3.0);
}

TEST(CcmathBasicTests, LerpCancellation)
{
	const auto check = [](auto one)
	{
		using T			 = decltype(one);
		using Limits	 = std::numeric_limits<T>;
		const T third	 = one / 3;
		const T expected = Limits::epsilon() / (Limits::digits % 2 == 0 ? -4 : 4);
		EXPECT_EQ(ccm::lerp(one, -2 * one, third), expected);
		EXPECT_EQ(ccm::lerp(-Limits::max(), Limits::max(), one / 2), 0);
		EXPECT_EQ(ccm::lerp(-Limits::max(), Limits::max(), one), Limits::max());
		EXPECT_EQ(ccm::lerp(-Limits::max(), one, 0 * one), -Limits::max());
		EXPECT_EQ(ccm::lerp(-Limits::max(), one, one), one);
		EXPECT_EQ(ccm::lerp(one, 3 * one, -one / 2), 0);
		EXPECT_EQ(ccm::lerp(0 * one, one, Limits::infinity()), Limits::infinity());
		EXPECT_EQ(ccm::lerp(one, 0 * one, Limits::infinity()), -Limits::infinity());
	};

	check(1.0F);
	check(1.0);
	check(1.0L);

	EXPECT_EQ(ccm::lerp(-0x1.c4f0dap+85F, -0x1.0e7b04p+103F, 0x1.becfc8p-2F), -0x1.d816dap+101F); // a + t * (b - a) misses by 2 ULPs.
	EXPECT_EQ(ccm::lerp(0x1.f9e5f4p+82F, -0x1.81c876p+122F, 0x1.4fb4eap-40F), 0x1.c98c96p+50F);	  // Opposite signs cancel 32 bits.
	EXPECT_EQ(ccm::lerp(0x1.4b5148p+41F, 0x1.558302p+64F, 0.5F), 0x1.558304p+63F);				  // Midpoint rounds down.
	EXPECT_EQ(ccm::lerp(0x1.d8ed7ep+79F, 0x1.d8ed7cp+79F, -0x1.93a068p+30F), 0x1.975242p+86F);	  // Extrapolation from adjacent floats.
}

TEST(CcmathBasicTests, LerpMonotoneNearZero)
{
	// Extrapolating by a quarter epsilon must not move either value toward zero.
	static_assert(ccm::lerp(1.0, 0x1p-54, -0x1p-54) >= 1.0);
	static_assert(ccm::lerp(-1.0, -0x1p-54, -0x1p-54) <= -1.0);

	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());

	for (const int mode : ccm::test::kCcmathRoundingModes)
	{
		SCOPED_TRACE(ccm::test::RoundingModeName(mode));
		const ccm::test::ScopedRoundingMode rounding(mode);
		ASSERT_TRUE(rounding.active());

		const volatile float weight = 0x1p-60F;
		for (const float low : {-2.0F, 1.0F})
		{
			const float high = low + 1.0F;
			EXPECT_GE(ccm::lerp(low, high, weight), low);
			EXPECT_LE(ccm::lerp(high, low, weight), high);
			EXPECT_LE(ccm::lerp(low, high, -weight), low);
			EXPECT_GE(ccm::lerp(high, low, -weight), high);
		}

		const auto check = [](auto one)
		{
			using T				   = decltype(one);
			const volatile T small = std::numeric_limits<T>::epsilon() / 4;
			EXPECT_GE(ccm::lerp(one, small, -small), one);
			EXPECT_LE(ccm::lerp(-one, -small, -small), -one);
			EXPECT_GE(ccm::_internal::gen::lerp_gen(one, small, -small), one);
			EXPECT_LE(ccm::_internal::gen::lerp_gen(-one, -small, -small), -one);
		};

		check(1.0F);
		check(1.0);
		check(1.0L);
	}
}

TEST(CcmathBasicTests, LerpAdjacentWeights)
{
	constexpr double min_normal = std::numeric_limits<double>::min();
	constexpr double start		= 1 + std::numeric_limits<double>::epsilon();
	static_assert(ccm::lerp(start, start / min_normal, -min_normal) == start * min_normal);

	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());

	const auto check = [](double a, double b, double t)
	{
		const volatile double before = std::nextafter(t, -std::numeric_limits<double>::infinity());
		const volatile double weight = t;
		EXPECT_GE(ccm::lerp(a, b, before), ccm::lerp(a, b, weight));
		EXPECT_GE(ccm::_internal::gen::lerp_gen(a, b, before), ccm::_internal::gen::lerp_gen(a, b, weight));
	};

	constexpr double below_one = 1 - std::numeric_limits<double>::epsilon();
	for (const int mode : ccm::test::kCcmathRoundingModes)
	{
		SCOPED_TRACE(ccm::test::RoundingModeName(mode));
		const ccm::test::ScopedRoundingMode rounding(mode);
		ASSERT_TRUE(rounding.active());

		check(below_one, -2.0, -1.0);
		check(below_one, -0x1p200, -0x1p-200);
		check(below_one * min_normal, -1.0, -min_normal);
		check(below_one * min_normal, -2 * min_normal, -1.0);

		const volatile double target = start / min_normal;
		EXPECT_EQ(ccm::lerp(start, target, -min_normal), start * min_normal);
	}
}

TEST(CcmathBasicTests, LerpAtFiniteLimit)
{
	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());

	for (const int mode : ccm::test::kCcmathRoundingModes)
	{
		SCOPED_TRACE(ccm::test::RoundingModeName(mode));
		const ccm::test::ScopedRoundingMode rounding(mode);
		ASSERT_TRUE(rounding.active());

		const auto check_saturation = [mode](auto one)
		{
			using T					= decltype(one);
			using Limits			= std::numeric_limits<T>;
			const volatile T target = ccm::scalbn(one, 2 * Limits::digits);
			const volatile T weight = -ccm::scalbn(one, Limits::max_exponent - Limits::digits - 2);
			for (const T sign : {-one, one})
			{
				const bool finite = mode == FE_TOWARDZERO || mode == (sign < 0 ? FE_UPWARD : FE_DOWNWARD);
				const T expected  = sign * (finite ? Limits::max() : Limits::infinity());
				EXPECT_EQ(ccm::lerp(sign, -sign * target, weight), expected);
				EXPECT_EQ(ccm::_internal::gen::lerp_gen(sign, -sign * target, weight), expected);
			}
		};

		check_saturation(1.0F);
		check_saturation(1.0);
		check_saturation(1.0L);

		for (const double sign : {-1.0, 1.0})
		{
			const volatile double endpoint = sign * std::numeric_limits<double>::max();
			const bool away				   = mode == (sign < 0 ? FE_DOWNWARD : FE_UPWARD);
			const double expected		   = away ? sign * 0x1p+1022 : endpoint / 4;

			ASSERT_TRUE(ccm::test::ClearFenvExceptions());
			const double forward = ccm::lerp(sign, endpoint, 0.25);
			const double reverse = ccm::lerp(endpoint, sign, 0.75);
			const int exceptions = ccm::test::CurrentFenvExceptions();
			EXPECT_EQ(forward, expected);
			EXPECT_EQ(reverse, expected);
			EXPECT_EQ(exceptions & (FE_INVALID | FE_OVERFLOW), 0);
		}

		const volatile double high = std::numeric_limits<double>::max();
		const double start		   = high * 0x1p-160;

		ASSERT_TRUE(ccm::test::ClearFenvExceptions());
		const double recovered = ccm::lerp(start, high, -0x1p-160);
		const double zero	   = ccm::lerp(high / 2, high, -1.0);
		const int exceptions   = ccm::test::CurrentFenvExceptions();
		EXPECT_EQ(recovered, start * 0x1p-160);
		EXPECT_EQ(zero, 0.0);
		EXPECT_EQ(std::signbit(zero), mode == FE_DOWNWARD);
		EXPECT_EQ(exceptions & (FE_INVALID | FE_OVERFLOW), 0);

		ASSERT_TRUE(ccm::test::ClearFenvExceptions());
		const double extrapolated = ccm::lerp(high / 2, high, 3.0);
		const int flags			  = ccm::test::CurrentFenvExceptions();
		EXPECT_EQ(extrapolated, mode == FE_DOWNWARD || mode == FE_TOWARDZERO ? high : std::numeric_limits<double>::infinity());
		EXPECT_EQ(flags & FE_INVALID, 0);
		if (ccm::test::ReportsFenvExceptions())
		{
			EXPECT_NE(flags & FE_OVERFLOW, 0);
		}
	}
}

TEST(CcmathBasicTests, LerpWidelySeparatedEndpoints)
{
	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());

	const volatile double weight = 0x1.0000000000003p-2;
	EXPECT_EQ(ccm::lerp(1.0, 0x1.8p+1023, weight), 0x1.8000000000005p+1021);

	const volatile double low = 0x1.0000000000001p-1022;
	ASSERT_TRUE(ccm::test::ClearFenvExceptions());
	const double value	 = ccm::lerp(0x1p+1023, low, 1.5);
	const int exceptions = ccm::test::CurrentFenvExceptions();
	EXPECT_EQ(value, -0x1p+1022);
	EXPECT_EQ(exceptions & FE_UNDERFLOW, 0);

	ASSERT_TRUE(ccm::test::ClearFenvExceptions());
	const double forward = ccm::lerp(-low, 0x1p+1023, 0.25);
	const double reverse = ccm::lerp(0x1p+1023, -low, 0.25);
	const int flags		 = ccm::test::CurrentFenvExceptions();
	EXPECT_EQ(forward, 0x1p+1021);
	EXPECT_EQ(reverse, 0x1.8p+1022);
	EXPECT_EQ(flags & FE_UNDERFLOW, 0);
}

TEST(CcmathBasicTests, LerpOverflowBoundary)
{
	const auto check = [](auto one)
	{
		using T		   = decltype(one);
		using Limits   = std::numeric_limits<T>;
		const T high   = ccm::scalbn(one, Limits::max_exponent - 1);
		const T weight = -(one - Limits::epsilon() / 2);

		for (const T sign : {-one, one})
		{
			for (const T low : {Limits::denorm_min(), 2 * one / Limits::epsilon()})
			{
				EXPECT_EQ(ccm::lerp(sign * high, sign * low, weight), sign * Limits::max());
				EXPECT_EQ(ccm::_internal::gen::lerp_gen(sign * high, sign * low, weight), sign * Limits::max());
				EXPECT_EQ(ccm::lerp(sign * high, -sign * low, weight), sign * Limits::infinity());
			}

			EXPECT_EQ(ccm::lerp(sign * high, T{}, weight), sign * Limits::infinity());
		}
	};

	check(1.0F);
	check(1.0);
	check(1.0L);

	const double midpoint_first = 0x1.5555555555555p+0;
	const double midpoint_last	= 2001599834386887.0 * std::numeric_limits<double>::denorm_min();
	EXPECT_EQ(ccm::lerp(midpoint_first, midpoint_last, -0x1.8p+1023), std::numeric_limits<double>::infinity()); // Exact overflow midpoint.
}

TEST(CcmathBasicTests, LerpIntegralEndpoints)
{
	using Limits = std::numeric_limits<double>;
	EXPECT_EQ(ccm::lerp(-2147483647 - 1, 2147483647U, 0.5), -0.5);
	EXPECT_EQ(ccm::lerp(0, -1, 0), 0);
	EXPECT_EQ(ccm::lerp(-1, 0, 1), 0);
	EXPECT_EQ(ccm::lerp(4, 4, Limits::infinity()), 4);
	EXPECT_EQ(ccm::lerp(4, -4, Limits::infinity()), -Limits::infinity());
	EXPECT_TRUE(std::isnan(ccm::lerp(1, 1, Limits::quiet_NaN())));
	EXPECT_EQ(ccm::lerp(1LL << 60, 1LL, 0x1.fffffffffffffp-1), 129); // Weight one step below 1.
}

TEST(CcmathBasicTests, LerpSignedZero)
{
	const auto check = [](auto one)
	{
		using T				  = decltype(one);
		const auto check_zero = [](T a, T b, T weight, bool negative)
		{
			SCOPED_TRACE(::testing::Message() << "a=" << a << " b=" << b << " t=" << weight);
			const T value = ccm::lerp(a, b, weight);
			EXPECT_EQ(value, 0);
			EXPECT_EQ(std::signbit(value), negative);
		};

		const T zero{};
		check_zero(-zero, zero, zero, true);
		check_zero(-zero, zero, -zero, true);
		check_zero(-zero, zero, one / 2, false);
		check_zero(-zero, zero, one, false);
		check_zero(zero, -zero, zero, false);
		check_zero(zero, -zero, -zero, false);
		check_zero(zero, -zero, one / 2, true);
		check_zero(zero, -zero, one, true);

		const T tiny = std::numeric_limits<T>::denorm_min();
		const T next = one + std::numeric_limits<T>::epsilon();
		check_zero(-tiny, zero, one / 2, true);
		check_zero(tiny, -zero, one / 2, false);
		check_zero(-tiny, zero, 3 * one / 4, true);
		check_zero(tiny, -zero, 3 * one / 4, false);
		check_zero(tiny, zero, next, true);
		check_zero(-tiny, -zero, next, false);
		check_zero(tiny, next, -tiny, true);
		check_zero(-tiny, -next, -tiny, false);
		check_zero(-tiny, -one, -tiny, true);
	};

	check(1.0F);
	check(1.0);
	check(1.0L);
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

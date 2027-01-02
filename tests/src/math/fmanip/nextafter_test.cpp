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
#include "utils/fenv_fixture.hpp"
#include "utils/fp_matcher.hpp"

#include <gtest/gtest.h>

#include <cerrno>
#include <cmath>
#include <limits>
#include <type_traits>

template <typename T>
void CheckAdjacentValues()
{
	using Limits	  = std::numeric_limits<T>;
	constexpr T above = T{1} + Limits::epsilon();
	constexpr T below = T{1} - Limits::epsilon() / 2;
	volatile T one	  = T{1};
	volatile T zero	  = T{0};
	volatile T low	  = Limits::min();
	volatile T high	  = Limits::max();
	ASSERT_TRUE(ccm::test::ClearFenvExceptions());
	ccm::test::ExpectFpEq(ccm::nextafter(one, one), T{1});
	ccm::test::ExpectFpEq(ccm::nextafter(zero, -zero), -T{0});
	ccm::test::ExpectFpEq(ccm::nextafter(one, -one), below);
	ccm::test::ExpectFpEq(ccm::nextafter(-one, one), -below);
	ccm::test::ExpectFpEq(ccm::nextup(one), above);
	ccm::test::ExpectFpEq(ccm::nextdown(-one), -above);
	ccm::test::ExpectFpEq(ccm::nextup(low), Limits::min() + Limits::denorm_min());
	ccm::test::ExpectFpEq(ccm::nextdown(ccm::nextup(low)), Limits::min());
	ccm::test::ExpectFpEq(ccm::nextup(ccm::nextdown(high)), Limits::max());
	EXPECT_TRUE(ccm::isnan(ccm::nextafter(one, Limits::quiet_NaN())));
	EXPECT_EQ(ccm::test::CurrentFenvExceptions() & (FE_INVALID | FE_OVERFLOW | FE_UNDERFLOW | FE_INEXACT), 0);

	ccm::test::ExpectFpEq(ccm::nextdown(low), Limits::min() - Limits::denorm_min());
	ccm::test::ExpectFpEq(ccm::nextup(high), Limits::infinity());
}

TEST(CcmathFmanipTests, AdjacentValuesAtBinadeAndRangeBoundaries)
{
	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());
	const ccm::test::ScopedRoundingMode rounding(FE_TONEAREST);
	ASSERT_TRUE(rounding.active());
	CheckAdjacentValues<float>();
	CheckAdjacentValues<double>();
}

template <typename T>
void CheckAdjacentReporting()
{
	using Bits	 = ccm::_internal::support::fp::FPBits<T>;
	using Limits = std::numeric_limits<T>;
	using namespace ccm::_internal::support::fenv;
	constexpr bool reports_errno = (ccm_math_err_handling() & get_mode(ccm_math_err_mode::eErrno)) != 0;
	constexpr T tiny			 = Limits::denorm_min();
	constexpr T inf				 = Limits::infinity();
	static_assert(ccm::nextup(T{0}) == tiny);
	static_assert(ccm::nextdown(-Limits::max()) == -inf);

	const auto check = [](auto step, T from, T expected, int exceptions)
	{
		volatile T input = from;
		ASSERT_TRUE(ccm::test::ClearFenvExceptions());
		const int saved_errno = errno;
		errno				  = EDOM;
		volatile T adjacent	  = step(input);
		const int observed	  = errno;
		errno				  = saved_errno;
		const int flags		  = ccm::test::CurrentFenvExceptions();

		ccm::test::ExpectFpEq<T>(adjacent, expected);
		EXPECT_FALSE(Bits{adjacent}.is_signaling_nan());
		EXPECT_EQ(observed, reports_errno && (exceptions & (FE_UNDERFLOW | FE_OVERFLOW)) != 0 ? ERANGE : EDOM);
		EXPECT_EQ(flags & (FE_INVALID | FE_UNDERFLOW | FE_OVERFLOW | FE_INEXACT), ccm::test::ReportsFenvExceptions() ? exceptions : 0);
	};

	const auto up = [](T x)
	{
		return ccm::nextup(x);
	};

	const auto down = [](T x)
	{
		return ccm::nextdown(x);
	};

	check(up, -T{0}, tiny, 0);
	check(down, T{0}, -tiny, 0);
	check(up, -tiny, -T{0}, 0);
	check(down, tiny, T{0}, 0);
	check(up, Limits::max(), inf, 0);
	check(down, -Limits::max(), -inf, 0);
	check(up, Limits::quiet_NaN(), Limits::quiet_NaN(), 0);
	check(down, Bits::signaling_nan().get_val(), Limits::quiet_NaN(), FE_INVALID);

	const auto after = [](T x)
	{
		return ccm::nextafter(x, Limits::infinity());
	};

	const auto toward = [](T x)
	{
		return ccm::nexttoward(x, -std::numeric_limits<long double>::infinity());
	};

	check(after, inf, inf, 0);
	check(after, T{0}, tiny, FE_UNDERFLOW | FE_INEXACT);
	check(after, Limits::max(), inf, FE_OVERFLOW | FE_INEXACT);
	check(toward, tiny, T{0}, FE_UNDERFLOW | FE_INEXACT);
	check(toward, -Limits::max(), -inf, FE_OVERFLOW | FE_INEXACT);
}

TEST(CcmathFmanipTests, AdjacentRangeAndNaNReporting)
{
	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());
	CheckAdjacentReporting<float>();
	CheckAdjacentReporting<double>();
	CheckAdjacentReporting<long double>();
}

TEST(CcmathFmanipTests, Nextafter)
{
	EXPECT_EQ(ccm::nextafter(1.0, 2.0), std::nextafter(1.0, 2.0));
	EXPECT_EQ(ccm::nextafter(-0.0, 1.0), std::nextafter(-0.0, 1.0));
	EXPECT_TRUE(std::isnan(ccm::nextafter(std::numeric_limits<double>::quiet_NaN(), 1.0)));
}

TEST(CcmathFmanipTests, NextafterPromotesBothArguments)
{
	static_assert(std::is_same_v<decltype(ccm::nextafter(1.0F, 2.0)), double>);
	static_assert(std::is_same_v<decltype(ccm::nextafter(1, 2.0L)), long double>);
	static_assert(ccm::nextafter(1, 2) == 1.0 + std::numeric_limits<double>::epsilon());
	static_assert(ccm::nextafter(1.0F, 2.0) == ccm::nextafter(1.0, 2.0F));

	EXPECT_EQ(ccm::nextafter(1.0F, 2), std::nextafter(1.0, 2.0));
	EXPECT_EQ(ccm::nextafter(1.0, 0.0F), std::nextafter(1.0, 0.0));
}

TEST(CcmathFmanipTests, NextupMatchesStdNextafterInfinity)
{
	EXPECT_EQ(ccm::nextup(1.0), std::nextafter(1.0, std::numeric_limits<double>::infinity()));
	EXPECT_EQ(ccm::nextupf(1.0F), std::nextafter(1.0F, std::numeric_limits<float>::infinity()));
	EXPECT_EQ(ccm::nextupl(1.0L), std::nextafter(1.0L, std::numeric_limits<long double>::infinity()));
}

TEST(CcmathFmanipTests, NextdownMatchesStdNextafterNegativeInfinity)
{
	EXPECT_EQ(ccm::nextdown(1.0), std::nextafter(1.0, -std::numeric_limits<double>::infinity()));
	EXPECT_EQ(ccm::nextdownf(1.0F), std::nextafter(1.0F, -std::numeric_limits<float>::infinity()));
	EXPECT_EQ(ccm::nextdownl(1.0L), std::nextafter(1.0L, -std::numeric_limits<long double>::infinity()));
}

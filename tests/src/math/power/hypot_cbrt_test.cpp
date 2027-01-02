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
#include "ccmath/math/power/__hypot/kernel.hpp"
#include "utils/fenv_fixture.hpp"
#include "utils/math_samples.hpp"
#include "utils/std_compare.hpp"
#include "utils/test_runtime.hpp"
#include "utils/ulp_suite.hpp"

#include <gtest/gtest.h>

#include <cerrno>
#include <cmath>
#include <limits>
#include <type_traits>

TEST(CcmathPowerTests, HypotKeepsLongDoubleExponentAndSignificand)
{
	using ccm::test::runtime_value;
	using Limits	 = std::numeric_limits<long double>;
	const auto unit	 = Limits::min();
	const auto large = Limits::max() / 8;
	const auto tiny	 = Limits::denorm_min();
	EXPECT_EQ(ccm::hypot(runtime_value(unit * 3), runtime_value(unit * 4)), 5 * unit);
	EXPECT_EQ(ccm::hypot(runtime_value(large), 0.0L), large);
	EXPECT_EQ(ccm::hypot(runtime_value(1.0L + Limits::epsilon()), 0.0L), 1.0L + Limits::epsilon());
	EXPECT_EQ(ccm::hypot(runtime_value(tiny * 3), runtime_value(tiny * 4)), 5 * tiny);
}

TEST(CcmathPowerTests, HypotMatchesStdGrid)
{
	for (std::size_t i = 0; i < ccm::test::samples::kHypotPairXDouble.size(); ++i)
	{
		SCOPED_TRACE(ccm::test::samples::kHypotPairXDouble[i]);
		SCOPED_TRACE(ccm::test::samples::kHypotPairYDouble[i]);
		ccm::test::ExpectSameFloatingAsStd(ccm::hypot(ccm::test::samples::kHypotPairXDouble[i], ccm::test::samples::kHypotPairYDouble[i]),
										   std::hypot(ccm::test::samples::kHypotPairXDouble[i], ccm::test::samples::kHypotPairYDouble[i]));
	}
}

TEST(CcmathPowerTests, HypotMatchesStdGridFloat)
{
	for (std::size_t i = 0; i < ccm::test::samples::kHypotPairXFloat.size(); ++i)
	{
		SCOPED_TRACE(ccm::test::samples::kHypotPairXFloat[i]);
		SCOPED_TRACE(ccm::test::samples::kHypotPairYFloat[i]);
		ccm::test::ExpectSameFloatingAsStd(ccm::hypot(ccm::test::samples::kHypotPairXFloat[i], ccm::test::samples::kHypotPairYFloat[i]),
										   std::hypot(ccm::test::samples::kHypotPairXFloat[i], ccm::test::samples::kHypotPairYFloat[i]));
	}
}

TEST(CcmathPowerTests, HypotEdgeCases)
{
	const double nan = std::numeric_limits<double>::quiet_NaN();
	const double inf = std::numeric_limits<double>::infinity();
	ccm::test::ExpectSameFloatingAsStd(ccm::hypot(nan, 1.0), std::hypot(nan, 1.0));
	ccm::test::ExpectSameFloatingAsStd(ccm::hypot(inf, 1.0), std::hypot(inf, 1.0));
	ccm::test::ExpectSameFloatingAsStd(ccm::hypot(nan, inf), std::hypot(nan, inf));
	ccm::test::ExpectSameFloatingAsStd(ccm::hypot(inf, nan), std::hypot(inf, nan));
	ccm::test::ExpectSameFloatingAsStd(ccm::hypot(0.0, 0.0), std::hypot(0.0, 0.0));
	ccm::test::ExpectSameFloatingAsStd(ccm::hypot(-0.0, 0.0), std::hypot(-0.0, 0.0));
}

TEST(CcmathPowerTests, HypotGenericOverflowBoundary)
{
	using ccm::_internal::gen::hypot_gen;
	using ccm::test::runtime_value;
	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());

	for (const int mode : ccm::test::kCcmathRoundingModes)
	{
		const ccm::test::ScopedRoundingMode rounding(mode);
		ASSERT_TRUE(rounding.active());
		SCOPED_TRACE(ccm::test::RoundingModeName(mode));

		const auto check = [mode](auto y, bool nearest_overflows, bool always_overflows)
		{
			using T = decltype(y);
			constexpr T maximum{std::numeric_limits<T>::max()};
			const bool rounds_up{mode == FE_UPWARD || (mode == FE_TONEAREST && nearest_overflows)};
			const bool overflow{rounds_up || always_overflows};
			ASSERT_TRUE(ccm::test::ClearFenvExceptions());
			const int saved_errno{errno};
			errno = 0;
			const T actual{hypot_gen(runtime_value(-y), runtime_value(maximum))};
			const int observed_errno{errno};
			errno = saved_errno;
			const int flags{ccm::test::CurrentFenvExceptions()};

			EXPECT_EQ(actual, rounds_up ? std::numeric_limits<T>::infinity() : maximum);
			EXPECT_EQ(std::fegetround(), mode);

			using namespace ccm::_internal::support::fenv;
			constexpr int errors = ccm_math_err_handling();
			EXPECT_EQ(observed_errno, (overflow && (errors & get_mode(ccm_math_err_mode::eErrno)) != 0) ? ERANGE : 0);

			if constexpr ((errors & get_mode(ccm_math_err_mode::eErrnoExcept)) != 0)
			{
				EXPECT_EQ(flags, FE_INEXACT | (overflow ? FE_OVERFLOW : 0));
			}
		};

		check(0x1p115F, false, false); // Only upward overflows.
		check(0x1p116F, true, false);  // Just past the overflow midpoint.
		check(std::numeric_limits<float>::max(), true, true);
		check(0x1p997, false, false);  // Only upward overflows.
		check(0x1.8p997, true, false); // Past the overflow midpoint.
		check(0x1p998, true, true);	   // Every mode overflows.
	}
}

TEST(CcmathPowerTests, HypotTypedAliases)
{
	EXPECT_DOUBLE_EQ(ccm::hypotf(3.0F, 4.0F), ccm::hypot(3.0F, 4.0F));
	EXPECT_EQ(ccm::hypotl(3.0L, 4.0L), ccm::hypot(3.0L, 4.0L));
}

TEST(CcmathPowerTests, HypotArithmeticOverloads)
{
	static_assert(std::is_same_v<decltype(ccm::hypot(3, 4.0F)), double>);
	static_assert(std::is_same_v<decltype(ccm::hypot(3.0L, 4)), long double>);
	static_assert(std::is_same_v<decltype(ccm::hypot(2.0F, 3.0F, 6)), double>);
	static_assert(std::is_same_v<decltype(ccm::hypot(2, 3.0L, 6.0)), long double>);

	static_assert(ccm::hypot(3, 4) == 5.0);
	static_assert(ccm::hypot(2, 3, 6) == 7.0);
	EXPECT_DOUBLE_EQ(ccm::hypot(3.0F, 4), 5.0);
	EXPECT_DOUBLE_EQ(ccm::hypot(2, 3.0, 6.0F), 7.0);
}

TEST(CcmathPowerTests, HypotRoundsIntoTheTopBinade)
{
	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());

	for (const int mode : ccm::test::kCcmathRoundingModes)
	{
		const ccm::test::ScopedRoundingMode rounding(mode);
		ASSERT_TRUE(rounding.active());
		SCOPED_TRACE(ccm::test::RoundingModeName(mode));

		// With both coordinates at max/2, the exact length is (2^p - 1)/sqrt(2) in top-binade ulps.
		const auto check = [mode](auto lower, auto upper, bool nearest_up)
		{
			using T			 = decltype(lower);
			const T x		 = ccm::test::runtime_value(std::numeric_limits<T>::max() / 2);
			const T expected = mode == FE_UPWARD || (mode == FE_TONEAREST && nearest_up) ? upper : lower;
			EXPECT_EQ(ccm::hypot(-x, x), expected);
			EXPECT_EQ(ccm::hypot(x, T(-0.0), -x), expected);
		};

		check(0x1.6a09e4p+127F, 0x1.6a09e6p+127F, false);			   // Nearest rounds down.
		check(0x1.6a09e667f3bcbp+1023, 0x1.6a09e667f3bccp+1023, true); // Nearest rounds up.
	}
}

TEST(CcmathPowerTests, HypotThreeArgsRoundsOnceAtTheSubnormalBoundary)
{
	using ccm::test::runtime_value;
	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());

	for (const int mode : ccm::test::kCcmathRoundingModes)
	{
		const ccm::test::ScopedRoundingMode rounding(mode);
		ASSERT_TRUE(rounding.active());
		SCOPED_TRACE(ccm::test::RoundingModeName(mode));
		const auto check = [mode](auto tiny)
		{
			using T		 = decltype(tiny);
			const T v	 = runtime_value(tiny);
			const T unit = mode == FE_TONEAREST || mode == FE_UPWARD ? v + v : v;
			EXPECT_EQ(ccm::hypot(v, -v, v), unit);
			EXPECT_EQ(ccm::hypot(v, T(0), v), mode == FE_UPWARD ? v + v : v);
			EXPECT_EQ(ccm::hypot(v, v, T(1)), mode == FE_UPWARD ? T(1) + std::numeric_limits<T>::epsilon() : T(1));
			EXPECT_EQ(ccm::hypot(T(3) * v, T(4) * v, T(12) * v), T(13) * v);
			const T axis = runtime_value(T(1) + std::numeric_limits<T>::epsilon());
			ASSERT_TRUE(ccm::test::ClearFenvExceptions());
			EXPECT_EQ(ccm::hypot(-axis, T(0), T(-0.0)), axis);
			EXPECT_EQ(ccm::hypot(T(0), axis, T(-0.0)), axis);
			EXPECT_EQ(ccm::hypot(T(-0.0), T(0), -axis), axis);
			EXPECT_EQ(ccm::test::CurrentFenvExceptions(), 0);
		};

		check(std::numeric_limits<float>::denorm_min());
		check(std::numeric_limits<double>::denorm_min());
		check(std::numeric_limits<long double>::denorm_min());
	}
}

TEST(CcmathPowerTests, HypotThreeArgsMatchesStd)
{
	ccm::test::ExpectSameFloatingAsStd(ccm::hypot(2.0, 3.0, 6.0), std::hypot(2.0, 3.0, 6.0));
	ccm::test::ExpectSameFloatingAsStd(ccm::hypot(2.0F, 3.0F, 6.0F), std::hypot(2.0F, 3.0F, 6.0F));
}

TEST(CcmathPowerTests, CbrtMatchesStdGrid)
{
	for (double input : ccm::test::samples::kCbrtDouble)
	{
		SCOPED_TRACE(input);
		ccm::test::ExpectSameFloatingAsStd(ccm::cbrt(input), std::cbrt(input));
	}
}

TEST(CcmathPowerTests, CbrtMatchesStdGridFloat)
{
	for (float input : ccm::test::samples::kCbrtFloat)
	{
		SCOPED_TRACE(input);
		ccm::test::ExpectSameFloatingAsStd(ccm::cbrt(input), std::cbrt(input));
	}
}

TEST(CcmathPowerTests, CbrtEdgeCases)
{
	const double nan = std::numeric_limits<double>::quiet_NaN();
	const double inf = std::numeric_limits<double>::infinity();
	ccm::test::ExpectSameFloatingAsStd(ccm::cbrt(nan), std::cbrt(nan));
	ccm::test::ExpectSameFloatingAsStd(ccm::cbrt(inf), std::cbrt(inf));
	ccm::test::ExpectSameFloatingAsStd(ccm::cbrt(-inf), std::cbrt(-inf));
}

TEST(CcmathPowerTests, CbrtTypedAliases)
{
	EXPECT_FLOAT_EQ(ccm::cbrtf(27.0F), ccm::cbrt(27.0F));
	EXPECT_EQ(ccm::cbrtl(27.0L), ccm::cbrt(27.0L));
}

TEST(CcmathPowerTests, HypotCbrtCompileTime)
{
	static_assert(ccm::hypot(3.0, 0.0) == 3.0);
	static_assert(ccm::hypot(2.0, 3.0, 6.0) == 7.0);
	static_assert(ccm::cbrt(8.0) == 2.0);
	static_assert(std::is_same_v<decltype(ccm::cbrt(8U)), double>);
	static_assert(ccm::cbrt(-8) == -2.0);

	constexpr double volume = 8.0;
	static_assert(ccm::cbrt<decltype(volume)>(volume) == 2.0);
}

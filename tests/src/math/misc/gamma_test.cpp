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
#include "utils/math_samples.hpp"
#include "utils/ulp_suite.hpp"

#include <gtest/gtest.h>

#include <ccmath/ccmath.hpp>

#include <cerrno>
#include <cfenv>
#include <cmath>
#include <limits>

namespace
{
	template <typename T, typename CcmFn, typename StdFn>
	void ExpectRelativeNearStd(T input, CcmFn ccm_fn, StdFn std_fn, T rel_tol)
	{
		const T actual	 = ccm_fn(input);
		const T expected = std_fn(input);
		if (actual == expected)
		{
			return;
		}

		const T scale = std::fabs(expected) > T(1) ? std::fabs(expected) : T(1);
		EXPECT_NEAR(actual, expected, rel_tol * scale);
	}
} // namespace

TEST(CcmathMiscTests, GammaStaticAssert)
{
	static_assert(ccm::tgamma(5.0) == 24.0, "tgamma has failed testing that it is static_assert-able!");
	static_assert(ccm::tgamma(1.0) == 1.0, "tgamma(1) should be 1");
}

TEST(CcmathMiscTests, GammaConstLongDouble)
{
	constexpr long double near_pole = -1.0L + std::numeric_limits<long double>::epsilon();
	static_assert(ccm::tgamma<decltype(near_pole)>(near_pole) == ccm::tgamma(near_pole));
	static_assert(ccm::lgamma<decltype(near_pole)>(near_pole) == ccm::lgamma(near_pole));

	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());

	for (const int mode : ccm::test::kCcmathRoundingModes)
	{
		SCOPED_TRACE(ccm::test::RoundingModeName(mode));
		const ccm::test::ScopedRoundingMode rounding(mode);
		ASSERT_TRUE(rounding.active());

		const volatile long double x = near_pole;
		ASSERT_TRUE(ccm::test::ClearFenvExceptions());
		const auto gamma	 = ccm::tgamma<decltype(near_pole)>(x);
		const auto logarithm = ccm::lgamma<decltype(near_pole)>(x);
		EXPECT_EQ(ccm::test::CurrentFenvExceptions() & (FE_INVALID | FE_DIVBYZERO), 0);
		EXPECT_TRUE(std::isfinite(gamma));
		EXPECT_TRUE(std::isfinite(logarithm));
		EXPECT_EQ(gamma, ccm::tgamma(x));
		EXPECT_EQ(logarithm, ccm::lgamma(x));
	}
}

TEST(CcmathMiscTests, GammaConstFloatOverflow)
{
	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());

	const auto check = [](float input, auto fn)
	{
		using namespace ccm::_internal::support::fenv;
		constexpr bool reports_errno = (ccm_math_err_handling() & get_mode(ccm_math_err_mode::eErrno)) != 0;
		SCOPED_TRACE(input);
		for (const int mode : ccm::test::kCcmathRoundingModes)
		{
			SCOPED_TRACE(ccm::test::RoundingModeName(mode));
			const ccm::test::ScopedRoundingMode rounding(mode);
			ASSERT_TRUE(rounding.active());

			const volatile float x = input;
			ASSERT_TRUE(ccm::test::ClearFenvExceptions());
			const int saved_errno{errno};
			errno = 0;
			const float value{fn(x)};
			const int observed_errno{errno};
			errno = saved_errno;
			const int flags{ccm::test::CurrentFenvExceptions()};

			const bool inward = mode == FE_DOWNWARD || mode == FE_TOWARDZERO;
			EXPECT_EQ(value, inward ? std::numeric_limits<float>::max() : std::numeric_limits<float>::infinity());
			EXPECT_EQ(observed_errno, reports_errno ? ERANGE : 0);
			EXPECT_EQ(flags & FE_OVERFLOW, ccm::test::ReportsFenvExceptions() ? FE_OVERFLOW : 0);
		}
	};

	check(36.0F, ccm::tgamma<const float>);
	check(std::numeric_limits<float>::max(), ccm::lgamma<const float>);
}

TEST(CcmathMiscTests, GammaEdgeCases)
{
	EXPECT_TRUE(std::isnan(ccm::tgamma(-1.0)));
	EXPECT_TRUE(std::isnan(ccm::tgamma(-2.0)));
	EXPECT_TRUE(std::isnan(ccm::tgamma(std::numeric_limits<double>::quiet_NaN())));
	EXPECT_TRUE(std::isnan(ccm::tgamma(-std::numeric_limits<double>::infinity())));
	EXPECT_EQ(ccm::tgamma(std::numeric_limits<double>::infinity()), std::numeric_limits<double>::infinity());
	EXPECT_EQ(ccm::tgamma(0.0), std::numeric_limits<double>::infinity());
	EXPECT_EQ(ccm::tgamma(-0.0), -std::numeric_limits<double>::infinity());
	EXPECT_EQ(ccm::tgamma(5.0), std::tgamma(5.0));
	EXPECT_EQ(ccm::tgamma(1.0), 1.0);
	EXPECT_EQ(ccm::gamma(5.0), ccm::tgamma(5.0));
}

TEST(CcmathMiscTests, GammaMatchesLibmDouble)
{
	for (double x : ccm::test::samples::kGammaProbeDouble)
	{
		SCOPED_TRACE(x);
		if (x < 0.0 && x == std::trunc(x))
		{
			continue;
		}
#if defined(_MSC_VER) && !defined(__clang__)
		ExpectRelativeNearStd(x, ccm::tgamma<double>, static_cast<double (*)(double)>(std::tgamma), 1e-6);
#else
		ccm::test::ExpectUlpUnaryVsStd(x, ccm::tgamma<double>, static_cast<double (*)(double)>(std::tgamma));
#endif
	}
}

TEST(CcmathMiscTests, GammaMatchesLibmFloat)
{
	for (float x : ccm::test::samples::kGammaProbeFloat)
	{
		SCOPED_TRACE(x);
		if (x < 0.0F && x == std::trunc(x))
		{
			continue;
		}

		ccm::test::ExpectUlpUnaryVsStd(x, ccm::tgamma<float>, static_cast<float (*)(float)>(std::tgamma));
	}
}

TEST(CcmathMiscTests, GammaFloatNearNegativePoles)
{
	const auto check = [](float input, float expected)
	{
		volatile float x = input;
		SCOPED_TRACE(input);
		EXPECT_FLOAT_EQ(ccm::tgamma(x), expected);
		EXPECT_FLOAT_EQ(ccm::gamma(x), expected);
		EXPECT_FLOAT_EQ(ccm::tgammaf(x), expected);
	};

	const volatile float near_pole = -1.0F + std::numeric_limits<float>::epsilon();
	EXPECT_EQ(ccm::tgamma<const float>(near_pole), ccm::tgamma(near_pole));

	check(-0x1.dep4F, 0x1.ec91fcp-105F);	  // Fuzz regression at -29.875.
	check(-0x1.effffep4F, -0x1.434dbap-94F);  // Next float above -31.
	check(-0x1.f00002p4F, 0x1.434ca4p-94F);	  // Next float below -31.
	check(-0x1.fffffep4F, 0x1.434dbcp-99F);	  // Next float above -32.
	check(-0x1.000002p5F, -0x1.434c16p-100F); // Next float below -32.
	check(-0x1.07fffep5F, -0x1.398238p-105F); // Next float above -33.
	check(-0x1.080002p5F, 0x1.398012p-105F);  // Next float below -33.
}

TEST(CcmathMiscTests, GammaFloatReductionBoundary)
{
	const auto check = [](float input, float expected)
	{
		volatile float x = input;
		EXPECT_LE(ulp_difference(ccm::_internal::impl::gamma_float_impl(x), expected), 1) << std::hexfloat << input;
	};

	check(-0x1.d3f70ap+3F, -0x1.fded1p-38F);  // Just above -14.625.
	check(-0x1.cff9eep+1F, 0x1.f656dap-3F);	  // Just above -3.625.
	check(-0x1.09fe5cp+4F, -0x1.f6102ap-46F); // Just above -16.625.
}

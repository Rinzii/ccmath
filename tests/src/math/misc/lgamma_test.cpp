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
#include <cfenv> // IWYU pragma: keep
#include <cmath>
#include <limits>

namespace
{
	struct LgammaProbe
	{
		double input;
		double rounded;
	};

	constexpr LgammaProbe kLgammaProbes[] = {
		{0.125, 0x1.027c4cfd515bp+1},
		{0.5, 0x1.250d048e7a1bdp-1},
		{0.875, 0x1.5fad6139c1203p-4},
		{1.5, -0x1.eeb95b094c191p-4},
		{2.5, 0x1.2383e809a67e8p-2},
		{3.75, 0x1.7c9ff21d3df69p+0},
		{4.5, 0x1.3a140a3a623cbp+1},
		{7.25, 0x1.c35701a50ff06p+2},
		{10.0, 0x1.99a8921a7f7cfp+3},
		{12.5, 0x1.2bbfe32d3aa7fp+4},
		{20.0, 0x1.3ab8153363985p+5},
		{30.0, 0x1.1d07353917231p+6},
		{50.0, 0x1.2121a930c6ec3p+7},
		{100.0, 0x1.67225b4879462p+8},
		{-0.25, 0x1.96ee685defb2dp+0},
		{-1.5, 0x1.b858151820f86p-1},
		{-2.5, -0x1.ccbf9f5ed0f16p-5},
		{-3.25, -0x1.3f0df81ba05ep-1},
		{-10.5, -0x1.e4b670d05976ap+3},
		{-15.25, -0x1.b1860b9f9cf35p+4},
		{0x1p-20, 0x1.bb9d3ac403d14p+3},
		{0x1p+4, 0x1.be636a63fd346p+4},
		{0x1p+10, 0x1.7b747c92489cap+12},
		{0x1p+20, 0x1.9b9d2fe521c68p+23},
		{-0x1.fffffffffffffp-1, 0x1.25e4f7b2737fap+5},
		{-0x1.0000000000001p+0, 0x1.205966f2b4f12p+5},
		{-0x1.921fb54442d18p+1, 0x1.fe5e672b2793ap-7},
		{-0x1.3ffffffffffffp+3, 0x1.2dc1bce24822dp+4},
	};

	double PublicLgammaReference(const LgammaProbe & probe)
	{
#if defined(CCM_CONFIG_SYSTEM_MATH)
		return std::lgamma(probe.input);
#else
		return ccm::_internal::builtin::has_runtime_lgamma<double> && probe.input >= 0.0 ? std::lgamma(probe.input) : probe.rounded;
#endif
	}
} // namespace

TEST(CcmathMiscTests, LgammaStaticAssert)
{
	static_assert(ccm::lgamma(1.0) == 0.0, "lgamma(1) should be 0");
	static_assert(ccm::lgamma(2.0) == 0.0, "lgamma(2) should be 0");
}

TEST(CcmathMiscTests, LgammaEdgeCases)
{
	EXPECT_TRUE(std::isnan(ccm::lgamma(std::numeric_limits<double>::quiet_NaN())));
	EXPECT_EQ(ccm::lgamma(std::numeric_limits<double>::infinity()), std::numeric_limits<double>::infinity());
	EXPECT_EQ(ccm::lgamma(-std::numeric_limits<double>::infinity()), std::numeric_limits<double>::infinity());
	EXPECT_EQ(ccm::lgamma(0.0), std::numeric_limits<double>::infinity());
	EXPECT_EQ(ccm::lgamma(-0.0), std::numeric_limits<double>::infinity());
	EXPECT_EQ(ccm::lgamma(-1.0), std::numeric_limits<double>::infinity());
	EXPECT_EQ(ccm::lgamma(-2.0), std::numeric_limits<double>::infinity());
	EXPECT_EQ(ccm::lgamma(1.0), 0.0);
	EXPECT_EQ(ccm::lgamma(2.0), 0.0);
}

TEST(CcmathMiscTests, LgammaLastFiniteInput)
{
	ccm::test::ForEachRoundingModeOrSkip(
		[](int)
		{
			const volatile double x = 0x1.754d9278b51a7p1014;
			ASSERT_TRUE(ccm::test::ClearFenvExceptions());
			const double value	 = ccm::_internal::lgamma_double(x);
			const int exceptions = ccm::test::CurrentFenvExceptions();
			EXPECT_GE(value, 0x1.ffffffffffffep1023);
			EXPECT_LE(value, std::numeric_limits<double>::max());
			EXPECT_EQ(exceptions & FE_OVERFLOW, 0);
		});
}

TEST(CcmathMiscTests, LgammaGenericPoleErrors)
{
	using namespace ccm::_internal::support::fenv;
	constexpr bool reports_errno	  = (ccm_math_err_handling() & get_mode(ccm_math_err_mode::eErrno)) != 0;
	constexpr bool reports_exceptions = (ccm_math_err_handling() & get_mode(ccm_math_err_mode::eErrnoExcept)) != 0;
	constexpr double infinity		  = std::numeric_limits<double>::infinity();
	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());

	for (double x : {-infinity, -2.0, -1.0, -0.0, 0.0, infinity})
	{
		SCOPED_TRACE(x);
		const bool pole = std::isfinite(x);
		ASSERT_TRUE(ccm::test::ClearFenvExceptions());
		const int saved_errno	 = errno;
		errno					 = 0;
		const double logarithm	 = ccm::_internal::lgamma_double(x);
		const int observed_errno = errno;
		errno					 = saved_errno;
		const int flags			 = ccm::test::CurrentFenvExceptions();
		EXPECT_EQ(logarithm, infinity);
		EXPECT_EQ(observed_errno, pole && reports_errno ? ERANGE : 0);
		EXPECT_EQ(flags & (FE_DIVBYZERO | FE_INVALID), pole && reports_exceptions ? FE_DIVBYZERO : 0);
	}
}

TEST(CcmathMiscTests, LgammaDoubleReferenceValues)
{
	for (const auto & probe : kLgammaProbes)
	{
		SCOPED_TRACE(probe.input);
		ccm::test::ExpectSameFloatingAsStd(ccm::_internal::lgamma_double(probe.input), probe.rounded);
		ccm::test::ExpectSameFloatingAsStd(ccm::lgamma(probe.input), PublicLgammaReference(probe));
	}
}

TEST(CcmathMiscTests, LgammaMatchesLibmFloat)
{
	for (float x : ccm::test::samples::kGammaProbeFloat)
	{
		SCOPED_TRACE(x);
		ccm::test::ExpectUlpUnaryVsStd(x, ccm::lgamma<float>, static_cast<float (*)(float)>(std::lgamma));
	}
}

TEST(CcmathMiscTests, LgammaSignAgreement)
{
	// std::lgamma stores sign in signgam on some platforms. Compare magnitude only for negative non-integers.
	const double samples[] = {-0.25, -1.5, -2.5, -3.25, -10.5};
	for (double x : samples)
	{
		SCOPED_TRACE(x);
		EXPECT_EQ(std::signbit(ccm::lgamma(x)), std::signbit(std::lgamma(x)));
	}
}

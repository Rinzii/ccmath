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
#include <cstddef>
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

	template <typename T>
	struct LgammaRoundingProbe
	{
		T input;
		T rounded[4];
	};

	constexpr LgammaRoundingProbe<float> kLgammaFloatProbes[] = {
		{-0x1.9c0102p+1F, {-0x1.e4e5b6p-2F, -0x1.e4e5b4p-2F, -0x1.e4e5b6p-2F, -0x1.e4e5b4p-2F}},
		{-0x1.9c01p+1F, {-0x1.e4e564p-2F, -0x1.e4e562p-2F, -0x1.e4e564p-2F, -0x1.e4e562p-2F}},
		{-0x1.9c0104p+1F, {-0x1.e4e608p-2F, -0x1.e4e606p-2F, -0x1.e4e608p-2F, -0x1.e4e606p-2F}},
		{-0x1p-2F, {0x1.96ee68p+0F, 0x1.96ee6ap+0F, 0x1.96ee68p+0F, 0x1.96ee68p+0F}},
		{-0x1.8p+0F, {0x1.b85816p-1F, 0x1.b85816p-1F, 0x1.b85814p-1F, 0x1.b85814p-1F}},
		{-0x1.4p+1F, {-0x1.ccbfap-5F, -0x1.ccbf9ep-5F, -0x1.ccbfap-5F, -0x1.ccbf9ep-5F}},
		{-0x1.0ap+5F, {-0x1.51c498p+6F, -0x1.51c498p+6F, -0x1.51c49ap+6F, -0x1.51c498p+6F}},
		{-0x1.fffffep+0F, {0x1.e7f9c2p+3F, 0x1.e7f9c4p+3F, 0x1.e7f9c2p+3F, 0x1.e7f9c2p+3F}},
		{-0x1.000002p+1F, {0x1.d1cb7ep+3F, 0x1.d1cb8p+3F, 0x1.d1cb7ep+3F, 0x1.d1cb7ep+3F}},
		{-0x1.7ffffep+1F, {0x1.aea3aap+3F, 0x1.aea3acp+3F, 0x1.aea3aap+3F, 0x1.aea3aap+3F}},
		{-0x1.800002p+1F, {0x1.aea3aap+3F, 0x1.aea3aap+3F, 0x1.aea3a8p+3F, 0x1.aea3a8p+3F}},
		{0x1.fffffep-1F, {0x1.2788d2p-25F, 0x1.2788d2p-25F, 0x1.2788dp-25F, 0x1.2788dp-25F}},
		{0x1.000002p+0F, {-0x1.2788ccp-24F, -0x1.2788ccp-24F, -0x1.2788cep-24F, -0x1.2788ccp-24F}},
		{0x1.748e06p+0F, {-0x1.f1872ep-4F, -0x1.f1872cp-4F, -0x1.f1872ep-4F, -0x1.f1872cp-4F}},
		{0x1.775b7ep+0F, {-0x1.f190dap-4F, -0x1.f190dap-4F, -0x1.f190dcp-4F, -0x1.f190dap-4F}},
		{0x1.fffffep+0F, {-0x1.b0ee5ep-25F, -0x1.b0ee5cp-25F, -0x1.b0ee5ep-25F, -0x1.b0ee5cp-25F}},
		{0x1.000002p+1F, {0x1.b0ee66p-24F, 0x1.b0ee66p-24F, 0x1.b0ee64p-24F, 0x1.b0ee64p-24F}},
		{0x1.ebed22p+2F, {0x1.f992f2p+2F, 0x1.f992f4p+2F, 0x1.f992f2p+2F, 0x1.f992f2p+2F}},
		{-0x1.fc2da2p+1F, {0x1.84b752p-2F, 0x1.84b752p-2F, 0x1.84b75p-2F, 0x1.84b75p-2F}},
		{-0x1.ade594p-30F, {0x1.446ab2p+4F, 0x1.446ab2p+4F, 0x1.446abp+4F, 0x1.446abp+4F}},
		{-0x1.fffffep+4F, {-0x1.118d78p+6F, -0x1.118d78p+6F, -0x1.118d7ap+6F, -0x1.118d78p+6F}},
		{-0x1.000002p+5F, {-0x1.145346p+6F, -0x1.145346p+6F, -0x1.145348p+6F, -0x1.145346p+6F}},
		{-0x1p-149F, {0x1.9d1dap+6F, 0x1.9d1dap+6F, 0x1.9d1d9ep+6F, 0x1.9d1d9ep+6F}},
		{-0x1.4p-1F, {0x1.554494p+0F, 0x1.554494p+0F, 0x1.554492p+0F, 0x1.554492p+0F}},
		{-0x1.3a7fcap+1F, {-0x1.e4cf24p-24F, -0x1.e4cf24p-24F, -0x1.e4cf26p-24F, -0x1.e4cf24p-24F}},
		{-0x1.5fb40cp+1F, {-0x1.1bbd52p-20F, -0x1.1bbd5p-20F, -0x1.1bbd52p-20F, -0x1.1bbd5p-20F}},
	};

	double PublicLgammaReference(const LgammaProbe & probe)
	{
		return probe.rounded;
	}
} // namespace

TEST(CcmathMiscTests, LgammaStaticAssert)
{
	static_assert(ccm::lgamma(-0x1.9c0102p+1F) == -0x1.e4e5b6p-2F);
	static_assert(ccm::lgamma(0x1.4ep+1) == 0x1.753887fb60e69p-2);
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

TEST(CcmathMiscTests, LgammaDoubleMpfrValues)
{
	ccm::test::ForEachRoundingModeOrSkip(
		[](int mode)
		{
			constexpr LgammaRoundingProbe<double> probes[] = {
				{-0x1.6f6083d111a7cp+1, {0x1.c09a057d49decp-2, 0x1.c09a057d49decp-2, 0x1.c09a057d49debp-2, 0x1.c09a057d49debp-2}},
				{-0x1.704cb7b6a232ap+1, {0x1.eef9edb1cd3a7p-2, 0x1.eef9edb1cd3a8p-2, 0x1.eef9edb1cd3a7p-2, 0x1.eef9edb1cd3a7p-2}},
				{-0x1.6f25065660a1fp+1, {0x1.b575a26cdf23ep-2, 0x1.b575a26cdf23ep-2, 0x1.b575a26cdf23dp-2, 0x1.b575a26cdf23dp-2}},
				{-0x1.6ef76da2533bp+1, {0x1.ad0f09087688bp-2, 0x1.ad0f09087688cp-2, 0x1.ad0f09087688bp-2, 0x1.ad0f09087688bp-2}},
				{-0x1.6348b15f78629p+1, {0x1.f8038e2a67514p-5, 0x1.f8038e2a67514p-5, 0x1.f8038e2a67513p-5, 0x1.f8038e2a67513p-5}},
				{0x1.070d834adaca8p+0, {-0x1.f4e632e39986fp-7, -0x1.f4e632e39986ep-7, -0x1.f4e632e39986fp-7, -0x1.f4e632e39986ep-7}},
				{0x1.fffffffffffffp-1, {0x1.2788cfc6fb61ap-54, 0x1.2788cfc6fb61ap-54, 0x1.2788cfc6fb619p-54, 0x1.2788cfc6fb619p-54}},
				{0x1.0000000000001p+0, {-0x1.2788cfc6fb617p-53, -0x1.2788cfc6fb617p-53, -0x1.2788cfc6fb618p-53, -0x1.2788cfc6fb617p-53}},
				{0x1.fffffffffffffp+0, {-0x1.b0ee6072093cdp-54, -0x1.b0ee6072093ccp-54, -0x1.b0ee6072093cdp-54, -0x1.b0ee6072093ccp-54}},
				{0x1.0000000000001p+1, {0x1.b0ee6072093d1p-53, 0x1.b0ee6072093d1p-53, 0x1.b0ee6072093dp-53, 0x1.b0ee6072093dp-53}},
				{-0x1.3a7fc9600f86cp+1, {0x1.0323b6d1fe86dp-54, 0x1.0323b6d1fe86dp-54, 0x1.0323b6d1fe86cp-54, 0x1.0323b6d1fe86cp-54}},
				{-0x1.5fb410a1bd901p+1, {0x1.8fb8530ba7689p-53, 0x1.8fb8530ba7689p-53, 0x1.8fb8530ba7688p-53, 0x1.8fb8530ba7688p-53}},
				{0x1.2ffffffffffffp+1, {0x1.9b07cb5d6e069p-3, 0x1.9b07cb5d6e069p-3, 0x1.9b07cb5d6e068p-3, 0x1.9b07cb5d6e068p-3}},
				{0x1.3p+1, {0x1.9b07cb5d6e073p-3, 0x1.9b07cb5d6e074p-3, 0x1.9b07cb5d6e073p-3, 0x1.9b07cb5d6e073p-3}},
				{0x1.3000000000001p+1, {0x1.9b07cb5d6e07dp-3, 0x1.9b07cb5d6e07ep-3, 0x1.9b07cb5d6e07dp-3, 0x1.9b07cb5d6e07dp-3}},
				{0x1.3436ca18b858cp+1, {0x1.c6c0fbfdf0c32p-3, 0x1.c6c0fbfdf0c32p-3, 0x1.c6c0fbfdf0c31p-3, 0x1.c6c0fbfdf0c31p-3}},
				{0x1.3695d7d6940e2p+1, {0x1.dfdc19e7e68b2p-3, 0x1.dfdc19e7e68b2p-3, 0x1.dfdc19e7e68b1p-3, 0x1.dfdc19e7e68b1p-3}},
				{0x1.4ep+1, {0x1.753887fb60e69p-2, 0x1.753887fb60e6ap-2, 0x1.753887fb60e69p-2, 0x1.753887fb60e69p-2}},
				{0x1.97a64p+1, {0x1.bd8e493d57f0cp-1, 0x1.bd8e493d57f0dp-1, 0x1.bd8e493d57f0cp-1, 0x1.bd8e493d57f0cp-1}},
				{0x1.affffffffffffp+1, {0x1.10d17244ceb7ep+0, 0x1.10d17244ceb7fp+0, 0x1.10d17244ceb7ep+0, 0x1.10d17244ceb7ep+0}},
				{0x1.bp+1, {0x1.10d17244ceb8p+0, 0x1.10d17244ceb81p+0, 0x1.10d17244ceb8p+0, 0x1.10d17244ceb8p+0}},
				{0x1.b000000000001p+1, {0x1.10d17244ceb83p+0, 0x1.10d17244ceb83p+0, 0x1.10d17244ceb82p+0, 0x1.10d17244ceb82p+0}},
				{0x1.ed116480100bfp+3, {0x1.a49ff06f50b8dp+4, 0x1.a49ff06f50b8ep+4, 0x1.a49ff06f50b8dp+4, 0x1.a49ff06f50b8dp+4}},
				{0x1p505, {0x1.5d0a1147dce24p+513, 0x1.5d0a1147dce25p+513, 0x1.5d0a1147dce24p+513, 0x1.5d0a1147dce24p+513}},	  // Scaled Stirling cutoff.
				{0x1p506, {0x1.5dbb835fd4b41p+514, 0x1.5dbb835fd4b42p+514, 0x1.5dbb835fd4b41p+514, 0x1.5dbb835fd4b41p+514}},	  // 1/(1680*x^2) < DBL_MIN.
				{0x1p510, {0x1.60814bbfb3fb5p+518, 0x1.60814bbfb3fb6p+518, 0x1.60814bbfb3fb5p+518, 0x1.60814bbfb3fb5p+518}},	  // 1/(156*x^2) < DBL_MIN.
				{0x1p600, {0x1.9ee3682cd3be4p+608, 0x1.9ee3682cd3be5p+608, 0x1.9ee3682cd3be4p+608, 0x1.9ee3682cd3be4p+608}},	  // 1/x^2 < DBL_TRUE_MIN.
				{0x1p1000, {0x1.5a12d6d005c94p+1009, 0x1.5a12d6d005c94p+1009, 0x1.5a12d6d005c93p+1009, 0x1.5a12d6d005c93p+1009}}, // Former scaling cutoff.
				{0x1.73d8e39b3a268p+1014, {0x1.fe001fb1fd3b1p+1023, 0x1.fe001fb1fd3b1p+1023, 0x1.fe001fb1fd3bp+1023, 0x1.fe001fb1fd3bp+1023}},
			};

			const auto index = static_cast<std::size_t>(ccm::test::ToRoundingModeKind(mode));

			for (const auto & probe : probes)
			{
				SCOPED_TRACE(probe.input);
				const double expected{probe.rounded[index]};
				const volatile double x{probe.input};
				ASSERT_TRUE(ccm::test::ClearFenvExceptions());
				ccm::test::ExpectSameFloatingAsStd(ccm::_internal::impl::lgamma_double_impl(x), expected);
				ccm::test::ExpectSameFloatingAsStd(ccm::lgamma(x), expected);

				if constexpr (std::numeric_limits<long double>::digits == std::numeric_limits<double>::digits)
				{
					ccm::test::ExpectSameFloatingAsStd(ccm::lgammal(x), static_cast<long double>(expected));
				}

				EXPECT_EQ(ccm::test::CurrentFenvExceptions() & (FE_OVERFLOW | FE_UNDERFLOW), 0);
				EXPECT_EQ(std::fegetround(), mode);
			}
		});
}

TEST(CcmathMiscTests, LgammaLastFiniteInput)
{
	ccm::test::ForEachRoundingModeOrSkip(
		[](int)
		{
			const volatile double x = 0x1.754d9278b51a7p1014;
			ASSERT_TRUE(ccm::test::ClearFenvExceptions());
			const double value	 = ccm::_internal::impl::lgamma_double_impl(x);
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

	const auto check = [=](auto input, auto logarithm)
	{
		SCOPED_TRACE(input);
		const bool pole{std::isfinite(input)};
		const volatile auto x = input;
		ASSERT_TRUE(ccm::test::ClearFenvExceptions());
		const int saved_errno{errno};
		errno = 0;
		const auto value{logarithm(x)};
		const int observed_errno{errno};
		errno = saved_errno;
		const int flags{ccm::test::CurrentFenvExceptions()};
		EXPECT_EQ(value, infinity);
		EXPECT_EQ(observed_errno, pole && reports_errno ? ERANGE : 0);
		EXPECT_EQ(flags & (FE_DIVBYZERO | FE_INVALID), pole && reports_exceptions ? FE_DIVBYZERO : 0);
	};

	for (double x : {-infinity, -2.0, -1.0, -0.0, 0.0, infinity})
	{
		check(x, ccm::_internal::impl::lgamma_double_impl);
		check(static_cast<float>(x), ccm::_internal::impl::lgamma_float_impl);
		check(static_cast<float>(x), ccm::lgammaf);
		check(x, ccm::lgamma<double>);
	}
}

TEST(CcmathMiscTests, LgammaDoubleReferenceValues)
{
	for (const auto & probe : kLgammaProbes)
	{
		SCOPED_TRACE(probe.input);
		ccm::test::ExpectSameFloatingAsStd(ccm::_internal::impl::lgamma_double_impl(probe.input), probe.rounded);
		ccm::test::ExpectSameFloatingAsStd(ccm::lgamma(probe.input), PublicLgammaReference(probe));
	}
}

TEST(CcmathMiscTests, LgammaFloatMpfrValues)
{
	ccm::test::ForEachRoundingModeOrSkip(
		[](int mode)
		{
			const auto index = static_cast<std::size_t>(ccm::test::ToRoundingModeKind(mode));

			for (const auto & probe : kLgammaFloatProbes)
			{
				SCOPED_TRACE(probe.input);
				const volatile float x = probe.input;
				ccm::test::ExpectSameFloatingAsStd(ccm::_internal::impl::lgamma_float_impl(x), probe.rounded[index]);
				ccm::test::ExpectSameFloatingAsStd(ccm::lgamma(x), probe.rounded[index]);
				EXPECT_EQ(std::fegetround(), mode);
			}
		});
}

TEST(CcmathMiscTests, LgammaMatchesLibmFloat)
{
	for (float x : ccm::test::samples::kGammaProbeFloat)
	{
		SCOPED_TRACE(x);
		const volatile float input{x};
		const float expected{static_cast<float>(std::lgamma(static_cast<double>(input)))};
		ccm::test::ExpectSameFloatingAsStd(ccm::lgamma(input), expected);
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

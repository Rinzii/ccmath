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
#include "ccmath/math/expo/__expm1/kernel.hpp"
#include "utils/fenv_fixture.hpp"
#include "utils/fp_matcher.hpp"
#include "utils/math_samples.hpp"
#include "utils/std_compare.hpp"
#include "utils/test_runtime.hpp"
#include "utils/ulp_suite.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cfenv>
#include <cmath>
#include <limits>

namespace
{

	// neighbours of -512 and -1024 and -1 are in hex since decimal cannot hold them exactly
	constexpr double kNextDoubleAboveMinus512  = -0x1.fffffffffffffp+8;
	constexpr double kNextDoubleBelowMinus512  = -0x1.0000000000001p+9;
	constexpr double kNextDoubleAboveMinus1024 = -0x1.fffffffffffffp+9;
	constexpr double kNextDoubleAboveMinusOne  = -0x1.fffffffffffffp-1;

	// -512 and -1024 are the edges of the exp special path
	constexpr std::array<double, 9> kExpm1LargeNegativeDouble = {
		kNextDoubleAboveMinus512,
		-512.0,
		kNextDoubleBelowMinus512,
		-708.0,
		-745.0,
		-746.0,
		kNextDoubleAboveMinus1024,
		-1024.0,
		std::numeric_limits<double>::lowest(),
	};

} // namespace

TEST(CcmathExponentialTests, Expm1IdentityAtZero)
{
	EXPECT_EQ(ccm::expm1(0.0), 0.0);
	EXPECT_EQ(ccm::expm1(-0.0), -0.0);
	EXPECT_FLOAT_EQ(ccm::expm1(0.0F), 0.0F);
}

TEST(CcmathExponentialTests, Expm1MatchesLibm)
{
	ccm::test::ExpectUlpUnaryOver(ccm::test::samples::kExpoDouble, ccm::expm1<double>, static_cast<double (*)(double)>(std::expm1));
	ccm::test::ExpectUlpUnaryOver(ccm::test::samples::kExpoFloat, ccm::expm1<float>, static_cast<float (*)(float)>(std::expm1));
	ccm::test::ExpectUnaryMatchesStd(0.1323242190755991, ccm::expm1<double>, static_cast<double (*)(double)>(std::expm1));
}

TEST(CcmathExponentialTests, Expm1LargeNegativeKernelRoundsByMode)
{
	ccm::test::ForEachRoundingModeOrSkip(
		[](int mode)
		{
#if !defined(CCM_CONFIG_HAS_FENV)
			if (mode != FE_TONEAREST)
			{
				return;
			}
#endif
			// the exact result sits just above -1 so upward and toward zero take the next double
			const double expected = (mode == FE_UPWARD || mode == FE_TOWARDZERO) ? kNextDoubleAboveMinusOne : -1.0;
			for (const double input : kExpm1LargeNegativeDouble)
			{
				SCOPED_TRACE(input);
				ccm::test::ExpectFpEq(ccm::_internal::gen::expm1_gen(ccm::test::runtime_value(input)), expected);
			}
		});
}

TEST(CcmathExponentialTests, Expm1LargeNegativeLongDoubleKernelRoundsByMode)
{
	ccm::test::ForEachRoundingModeOrSkip(
		[](int mode)
		{
#if !defined(CCM_CONFIG_HAS_FENV)
			if (mode != FE_TONEAREST)
			{
				return;
			}
#endif
			long double expected = -1.0L;
			if (mode == FE_UPWARD || mode == FE_TOWARDZERO)
			{
#if defined(CCM_CONFIG_DETERMINISTIC)
				expected = kNextDoubleAboveMinusOne;
#else
				expected = std::nextafter(-1.0L, 0.0L);
#endif
			}
			ccm::test::ExpectFpEq(ccm::_internal::gen::expm1_gen(ccm::test::runtime_value(-1024.0L)), expected);
		});
}

TEST(CcmathExponentialTests, Expm1LongDoubleQuietNanRaisesNoInvalid)
{
	std::feclearexcept(FE_ALL_EXCEPT);
	const long double result = ccm::_internal::gen::expm1_gen(ccm::test::runtime_value(std::numeric_limits<long double>::quiet_NaN()));
	EXPECT_TRUE(std::isnan(result));
	EXPECT_EQ(std::fetestexcept(FE_INVALID), 0);
}

TEST(CcmathExponentialTests, Expm1LargeNegativeKernelIsMinusOne)
{
#if CCM_CONSTEXPR_ROUNDING_MODE == FE_TONEAREST
	namespace gen = ccm::_internal::gen;

	static_assert(gen::expm1_gen(kNextDoubleAboveMinus512) == -1.0, "expm1 kernel must return -1 just above -512");
	static_assert(gen::expm1_gen(-512.0) == -1.0, "expm1 kernel must return -1 at -512");
	static_assert(gen::expm1_gen(-708.0) == -1.0, "expm1 kernel must return -1 at -708");
	static_assert(gen::expm1_gen(-746.0) == -1.0, "expm1 kernel must return -1 at -746");
	static_assert(gen::expm1_gen(kNextDoubleAboveMinus1024) == -1.0, "expm1 kernel must return -1 just above -1024");
	static_assert(gen::expm1_gen(-1024.0) == -1.0, "expm1 kernel must return -1 at -1024");
	static_assert(gen::expm1_gen(-708.0L) == -1.0L, "expm1 long double kernel must return -1 at -708");
	static_assert(gen::expm1_gen(-708.0F) == -1.0F, "expm1 float kernel must return -1 at -708");
#endif
}

TEST(CcmathExponentialTests, Expm1LargeNegativePublicIsMinusOne)
{
#if CCM_CONSTEXPR_ROUNDING_MODE == FE_TONEAREST
	static_assert(ccm::expm1(-708.0) == -1.0, "expm1 must return -1 at -708 in constant evaluation");
	static_assert(ccm::expm1f(-708.0F) == -1.0F, "expm1f must return -1 at -708 in constant evaluation");
	static_assert(ccm::expm1l(-708.0L) == -1.0L, "expm1l must return -1 at -708 in constant evaluation");
#endif

	for (const double input : kExpm1LargeNegativeDouble)
	{
		SCOPED_TRACE(input);
		ccm::test::ExpectFpEq(ccm::expm1(ccm::test::runtime_value(input)), -1.0);
	}
	ccm::test::ExpectFpEq(ccm::expm1f(ccm::test::runtime_value(-708.0F)), -1.0F);
	ccm::test::ExpectFpEq(ccm::expm1l(ccm::test::runtime_value(-708.0L)), -1.0L);
}

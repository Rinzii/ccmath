/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "ccmath/__internal/config/type_support.hpp"
#include "ccmath/ccmath.hpp"
#include "ccmath/math/power/__pow/kernel.hpp"
#include "pow_rounding.hpp"
#include "utils/fenv_fixture.hpp"
#include "utils/test_runtime.hpp"
#include "utils/ulp_suite.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <ios>
#include <limits>

namespace
{
	template <typename T>
	void ExpectParityResult(T exponent, T expected, CCM_TEST_CALLER)
	{
		SCOPED_TRACE(::testing::Message() << std::hexfloat << "backend=pow exponent=" << exponent << CCM_TEST_TRACE_CALLER);
		const T actual = ccm::pow<T>(static_cast<T>(-1.0), exponent);
		ccm::test::ExpectSameFloatingAsStd(actual, expected, 0);
	}

	template <typename T>
	void ExpectNegativeBaseDomainError(T exponent, CCM_TEST_CALLER)
	{
		SCOPED_TRACE(::testing::Message() << std::hexfloat << "backend=pow exponent=" << exponent << CCM_TEST_TRACE_CALLER);
		const T actual	 = ccm::pow<T>(static_cast<T>(-2.0), exponent);
		const T expected = static_cast<T>(std::pow(static_cast<T>(-2.0), exponent));
		EXPECT_TRUE(std::isnan(actual));
		ccm::test::ExpectSameFloatingAsStd(actual, expected);
	}

	template <typename T>
	void ExpectGenParityResult(T exponent, T expected, CCM_TEST_CALLER)
	{
		SCOPED_TRACE(::testing::Message() << std::hexfloat << "backend=pow_gen exponent=" << exponent << CCM_TEST_TRACE_CALLER);
		const T actual = ccm::_internal::gen::pow_gen(static_cast<T>(-1.0), exponent);
		ccm::test::ExpectSameFloatingAsStd(actual, expected, 0);
	}

	template <typename T>
	void ExpectGenNegativeBaseDomainError(T exponent, CCM_TEST_CALLER)
	{
		SCOPED_TRACE(::testing::Message() << std::hexfloat << "backend=pow_gen exponent=" << exponent << CCM_TEST_TRACE_CALLER);
		const T actual	 = ccm::_internal::gen::pow_gen(static_cast<T>(-2.0), exponent);
		const T expected = static_cast<T>(std::pow(static_cast<T>(-2.0), exponent));
		EXPECT_TRUE(std::isnan(actual));
		ccm::test::ExpectSameFloatingAsStd(actual, expected);
	}
} // namespace

TEST(CcmathPowerIntegerBoundaryTests, FloatParityThresholdsAroundTwoTo23AndTwoTo24)
{
	ExpectParityResult(8388607.0F, -1.0F);														   // 2^23 - 1.
	ExpectParityResult(8388608.0F, 1.0F);														   // Unit spacing starts.
	ExpectParityResult(8388609.0F, -1.0F);														   // 2^23 + 1.
	ExpectParityResult(16777215.0F, -1.0F);														   // Largest odd float.
	ExpectParityResult(16777216.0F, 1.0F);														   // Spacing doubles to 2.
	ExpectParityResult(std::nextafter(16777216.0F, std::numeric_limits<float>::infinity()), 1.0F); // 2^24 + 2.
	ExpectParityResult(-8388607.0F, -1.0F);														   // 1 - 2^23.
	ExpectParityResult(-8388608.0F, 1.0F);														   // -2^23.
	ExpectParityResult(std::numeric_limits<float>::max(), std::pow(-1.0F, std::numeric_limits<float>::max()));
}

TEST(CcmathPowerIntegerBoundaryTests, FloatNonIntegerExponentsRemainDomainErrors)
{
	ExpectNegativeBaseDomainError(0.5F);
	ExpectNegativeBaseDomainError(1.5F);
	ExpectNegativeBaseDomainError(3.5F);
	ExpectNegativeBaseDomainError(-3.5F);
	ExpectNegativeBaseDomainError(std::nextafter(1.0F, 2.0F));
}

TEST(CcmathPowerIntegerBoundaryTests, DoubleParityThresholdsAroundTwoTo52AndTwoTo53)
{
	ExpectParityResult(0x1.ffffffffffffep51, -1.0);												// 2^52 - 1.
	ExpectParityResult(0x1.0p52, 1.0);															// Unit spacing starts.
	ExpectParityResult(0x1.0000000000001p52, -1.0);												// 2^52 + 1.
	ExpectParityResult(0x1.fffffffffffffp52, -1.0);												// Largest odd double.
	ExpectParityResult(0x1.0p53, 1.0);															// Spacing doubles to 2.
	ExpectParityResult(std::nextafter(0x1.0p53, std::numeric_limits<double>::infinity()), 1.0); // 2^53 + 2.
	ExpectParityResult(-0x1.ffffffffffffep51, -1.0);											// 1 - 2^52.
	ExpectParityResult(-0x1.0p52, 1.0);
	ExpectParityResult(std::numeric_limits<double>::max(), std::pow(-1.0, std::numeric_limits<double>::max()));
}

TEST(CcmathPowerIntegerBoundaryTests, HugeDoubleExponentRoundsAtBothEnds)
{
	constexpr double above = 0x1.0000000000001p0;
	constexpr double below = 0x1.fffffffffffffp-1;
	constexpr double first = 0x1.74910d52d3053p62; // Huge exponent cutoff in pow.
	using Limits		   = std::numeric_limits<double>;
#if CCMATH_TEST_CONSTEXPR_MULTIWORD_MUL && defined(CCMATH_HAS_PERMISSIVE_ERRNO_CONSTANTS)
	static_assert(ccm::pow(above, first) == Limits::infinity());
	static_assert(ccm::pow(below, first) == 0.0);
#endif
	ccm::test::ForEachRoundingModeOrSkip(
		[&](int mode)
		{
#ifdef CCM_CONFIG_DISABLE_FENV
			if (mode != FE_TONEAREST)
			{
				return;
			}
#endif
			const double large = mode == FE_DOWNWARD || mode == FE_TOWARDZERO ? Limits::max() : Limits::infinity();
			const double small = mode == FE_UPWARD ? Limits::denorm_min() : 0.0;

			for (double y : {first, Limits::max()})
			{
				for (double sign : {-1.0, 1.0})
				{
					EXPECT_EQ(ccm::pow(ccm::test::runtime_value(sign * above), ccm::test::runtime_value(y)), large);
					EXPECT_EQ(ccm::pow(ccm::test::runtime_value(sign * below), ccm::test::runtime_value(-y)), large);
					EXPECT_EQ(ccm::pow(ccm::test::runtime_value(sign * below), ccm::test::runtime_value(y)), small);
					EXPECT_EQ(ccm::pow(ccm::test::runtime_value(sign * above), ccm::test::runtime_value(-y)), small);
				}

				EXPECT_EQ(ccm::pow(ccm::test::runtime_value(-1.0), ccm::test::runtime_value(y)), 1.0);
			}
		});
}

TEST(CcmathPowerIntegerBoundaryTests, PowersAtMinimumNormalRoundOnTheSubnormalGrid)
{
	struct BoundaryCase
	{
		double base;
		double exponent;
		bool nearest_is_normal;
	};

	// MPFR binary64 with subnormalization places each magnitude strictly between the largest subnormal and the smallest normal.
	constexpr BoundaryCase cases[] = {
		{0x1.fc32b9ec8ff0bp+10, -93.0, false},
		{0x1.5cc676a043326p+31, -32.5, false},
		{0x1.6c19f9608f652p+33, -30.5, true},
		{0x1.d0896ca46967bp+35, -28.5, false},
		{0x1.2f03b9525cc9cp+55, -18.5, true},
		{0x1.7e66fcc069b61p+107, -9.5, false},
		{0x1.c35fedd14b862p+185, -5.5, true},
		{0x1.428a2f98d728bp+681, -1.5, true},
		{-0x1.10a688680a753p-93, 11.0, true},
		{-0x1.d2cd4a3ec542dp-69, 15.0, true},
		{-0x1.0cc2994a84f3dp-18, 57.0, true},
		{-0x1.fc32b9ec8ff0bp+10, -93.0, false},
	};
	constexpr double normal	   = 0x1p-1022;
	constexpr double subnormal = 0x0.fffffffffffffp-1022;
#if CCMATH_TEST_CONSTEXPR_MULTIWORD_MUL && defined(CCMATH_HAS_PERMISSIVE_ERRNO_CONSTANTS)
	constexpr int constexpr_mode = ccm::_internal::support::fenv::constant_eval_rounding_mode();
	static_assert(ccm::pow(cases[0].base, cases[0].exponent) == (constexpr_mode == CCM_FE_UPWARD ? normal : subnormal));
#endif
	ccm::test::ForEachRoundingModeOrSkip(
		[&](int mode)
		{
#ifdef CCM_CONFIG_DISABLE_FENV
			if (mode != FE_TONEAREST)
			{
				return;
			}
#endif
			for (const auto & c : cases)
			{
				SCOPED_TRACE(::testing::Message() << std::hexfloat << c.base << " ^ " << c.exponent);
				const bool negative			= c.base < 0.0;
				const bool normal_magnitude = mode == FE_TONEAREST ? c.nearest_is_normal : mode == (negative ? FE_DOWNWARD : FE_UPWARD);
				const double magnitude		= normal_magnitude ? normal : subnormal;
				ccm::test::ExpectPowRounding(
					c.base, c.exponent, mode, negative ? -magnitude : magnitude, negative ? -normal : subnormal, negative ? -subnormal : normal);
			}
		});
}

TEST(CcmathPowerIntegerBoundaryTests, DoubleNonIntegerExponentsRemainDomainErrors)
{
	ExpectNegativeBaseDomainError(0.5);
	ExpectNegativeBaseDomainError(1.5);
	ExpectNegativeBaseDomainError(3.5);
	ExpectNegativeBaseDomainError(-3.5);
	ExpectNegativeBaseDomainError(std::nextafter(1.0, 2.0));
}

TEST(CcmathPowerIntegerBoundaryTests, LongDoubleParityThresholdsRespectPlatformShape)
{
#if defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT64)
	ExpectParityResult(static_cast<long double>(0x1.fffffffffffffp52), static_cast<long double>(-1.0)); // Largest odd double.
	ExpectParityResult(static_cast<long double>(0x1.0p53), static_cast<long double>(1.0));				// Spacing doubles to 2.
	ExpectNegativeBaseDomainError(static_cast<long double>(1.5));
#elif defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT80)
	const long double two_to_62 = 0x1.0p62L;
	ExpectGenParityResult(two_to_62 - 1.0L, -1.0L);
	ExpectGenParityResult(two_to_62, 1.0L);
	ExpectGenParityResult(two_to_62 + 1.0L, -1.0L);
	ExpectGenParityResult(two_to_62 + 2.0L, 1.0L);
	ExpectGenParityResult(0x1.0p63L - 1.0L, -1.0L);
	ExpectGenParityResult(0x1.0p63L, 1.0L); // Unit spacing starts.
	ExpectGenParityResult(0x1.0p64L, 1.0L); // Spacing doubles to 2.
	ExpectGenParityResult(0x1.0p65L, 1.0L); // Spacing doubles to 4.
	ExpectGenParityResult(std::nextafter(0x1.0p65L, std::numeric_limits<long double>::infinity()),
						  std::pow(-1.0L, std::nextafter(0x1.0p65L, std::numeric_limits<long double>::infinity()))); // 2^65 + 4.
	ExpectGenNegativeBaseDomainError(1.5L);
#elif defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT128)
	constexpr long double large_odd = 0x1p64L + 1.0L;
	constexpr long double infinity	= std::numeric_limits<long double>::infinity();
	const long double fractional	= std::nextafter(0x1p64L, infinity);
	ExpectParityResult(3.0L, -1.0L);
	ExpectParityResult(4.0L, 1.0L);
	ExpectNegativeBaseDomainError(fractional);
	ExpectParityResult(large_odd, -1.0L);
	ExpectNegativeBaseDomainError(1.5L);

	ExpectGenNegativeBaseDomainError(fractional);
	ExpectGenParityResult(large_odd, -1.0L);
	ExpectGenParityResult(-large_odd, -1.0L);
	ExpectGenParityResult(0x1p64L, 1.0L); // Beyond uint64_t.
	ccm::test::ExpectSameFloatingAsStd(ccm::_internal::gen::pow_gen(-0.0L, -large_odd), -infinity, 0);
	ccm::test::ExpectSameFloatingAsStd(ccm::_internal::gen::pow_gen(-infinity, -large_odd), -0.0L, 0);
	ccm::test::ExpectSameFloatingAsStd(ccm::_internal::gen::pow_gen(std::nextafter(1.0L, 0.0L), infinity), 0.0L, 0);
	ExpectGenParityResult(0x1p112L + 1.0L, -1.0L); // First odd above 2^112.
	ExpectGenParityResult(0x1p113L, 1.0L);		   // Spacing doubles to 2.
#else
	GTEST_SKIP() << "unknown long double representation";
#endif
}

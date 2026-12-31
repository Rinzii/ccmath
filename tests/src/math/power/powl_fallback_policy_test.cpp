/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "ccmath/__internal/config/long_double_format.hpp"
#include "ccmath/__internal/config/powl_policy.hpp"
#include "ccmath/ccmath.hpp"
#include "ccmath/math/power/__pow/kernel.hpp"
#include "oracle/powl_path_reporting.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <iostream>
#include <limits>

namespace
{
	using ccm::test::oracle::classify_powl_gen_path;
	using ccm::test::oracle::powl_path_is_native_phase1;
	using ccm::test::oracle::powl_path_is_reduced_precision;
	using ccm::test::oracle::PowlImplementationPath;

	void ExpectPath(long double base, long double exponent, PowlImplementationPath expected)
	{
		EXPECT_EQ(classify_powl_gen_path(base, exponent), expected) << "base=" << base << " exponent=" << exponent;
	}
} // namespace

TEST(PowlFallbackPolicy, ReportsFallbackPolicyState)
{
	std::cout << "powl fallback policy enabled=" << (ccm::_internal::config::reduced_precision_powl_fallback_enabled() ? "yes" : "no")
			  << " format=" << ccm::_internal::config::long_double_format_name(ccm::_internal::config::detect_long_double_format()) << '\n';
}

TEST(PowlFallbackPolicy, Ld64AliasIsNotReducedPrecision)
{
	if (ccm::_internal::config::detect_long_double_format() != ccm::_internal::config::LongDoubleFormat::eDouble)
	{
		GTEST_SKIP() << "double-shaped long double required";
	}

	ExpectPath(2.0L, 0.5L, PowlImplementationPath::Ld64DoubleAlias);
	EXPECT_FALSE(powl_path_is_reduced_precision(PowlImplementationPath::Ld64DoubleAlias));
	EXPECT_TRUE(powl_path_is_native_phase1(PowlImplementationPath::Ld64DoubleAlias));

	const long double actual   = ccm::_internal::gen::pow_gen(2.0L, 10.0L);
	const long double expected = static_cast<long double>(ccm::_internal::gen::pow_gen(2.0, 10.0));
	EXPECT_EQ(actual, expected);
}

#if defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT80)
TEST(PowlFallbackPolicy, Ld80BoundedIntegerDoesNotUseReducedFallback)
{
	ExpectPath(2.0L, 10.0L, PowlImplementationPath::Ld80BoundedInteger);
	ExpectPath(3.0L, -1.0L, PowlImplementationPath::Ld80BoundedInteger);
	ExpectPath(3.0L, 10.0L, PowlImplementationPath::Ld80BoundedInteger);
	ExpectPath(0x3p-8300L, 2.0L, PowlImplementationPath::Ld80GeneralFinite); // Below half the least subnormal.
	ExpectPath(0x3p8200L, -2.0L, PowlImplementationPath::Ld80GeneralFinite); // Inexact subnormal reciprocal square.
	EXPECT_FALSE(powl_path_is_reduced_precision(classify_powl_gen_path(2.0L, 10.0L)));
	EXPECT_EQ(ccm::_internal::gen::pow_gen(2.0L, 10.0L), 1024.0L);
}

TEST(PowlFallbackPolicy, Ld80ExactSubnormalUsesNativePrecision)
{
	constexpr auto path = PowlImplementationPath::Ld80ExactSubnormal;
	ExpectPath(0x3p-8200L, 2.0L, path);	 // Exact 9 * 2^-16400.
	ExpectPath(0x9p-10928L, 1.5L, path); // Exact 27 * 2^-16392.
	EXPECT_TRUE(powl_path_is_native_phase1(path));
	EXPECT_FALSE(powl_path_is_reduced_precision(path));
	EXPECT_STREQ(ccm::test::oracle::powl_path_name(path), "ld80_exact_subnormal");
}

TEST(PowlFallbackPolicy, Ld80SpecialCaseDoesNotUseReducedFallback)
{
	ExpectPath(2.0L, 0.0L, PowlImplementationPath::Ld80SpecialCase);
	ExpectPath(1.0L, 2.0L, PowlImplementationPath::Ld80SpecialCase);
	EXPECT_EQ(ccm::_internal::gen::pow_gen(2.0L, 0.0L), 1.0L);
}

TEST(PowlFallbackPolicy, Ld80GeneralRealExponentUsesNativeKernel)
{
	const long double base	   = 2.0L;
	const long double exponent = 0.5L;

	ExpectPath(base, exponent, PowlImplementationPath::Ld80GeneralFinite);
	EXPECT_FALSE(powl_path_is_reduced_precision(classify_powl_gen_path(base, exponent)));
	const long double actual = ccm::_internal::gen::pow_gen(base, exponent);
	EXPECT_NEAR(static_cast<double>(actual), std::sqrt(2.0), 0x1.0p-50);
}
#endif

#if defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT128)
TEST(PowlFallbackPolicy, Ld128UsesNativePrecision)
{
	constexpr long double adjacent = 0x1.0000000000000000000000000001p0L;
	static_assert(ccm::_internal::gen::pow_gen(adjacent, 1.0L) == adjacent);
	static_assert(ccm::_internal::gen::pow_gen(2.0L, -16494.0L) == std::numeric_limits<long double>::denorm_min());
	EXPECT_EQ(ccm::_internal::gen::pow_gen(0x1p-10000L, -1.0L), 0x1p10000L);					  // Reciprocal beyond double range.
	EXPECT_EQ(ccm::_internal::gen::pow_gen(-1.0L, 0x1.0000000000000000000000000001p112L), -1.0L); // Odd exponent 2^112 + 1.
	EXPECT_EQ(ccm::_internal::gen::pow_gen(81.0L, 0.25L), 3.0L);

	ExpectPath(1.5L, 1.25L, PowlImplementationPath::Ld128Native);
	ExpectPath(2.0L, 3.0L, PowlImplementationPath::Ld128Native);
	EXPECT_EQ(ccm::_internal::gen::pow_gen(2.0L, 3.0L), 8.0L);
	ExpectPath(2.0L, 0.5L, PowlImplementationPath::Ld128Native);
	EXPECT_TRUE(powl_path_is_native_phase1(PowlImplementationPath::Ld128Native));
	EXPECT_FALSE(powl_path_is_reduced_precision(PowlImplementationPath::Ld128Native));
	EXPECT_EQ(ccm::_internal::gen::pow_gen(2.0L, 1200.0L), 0x1p1200L);				   // Beyond double range.
	EXPECT_EQ(ccm::_internal::gen::pow_gen(-1.0L, 0x1p100L + 1.0L), -1.0L);			   // Odd beyond 64 bits.
	EXPECT_EQ(ccm::_internal::gen::pow_gen(1.0L + 0x1p-112L, 2.0L), 1.0L + 0x1p-111L); // Square rounds to 1 + 2 ULPs.
}
#elif !defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT64) && !defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT80)
TEST(PowlFallbackPolicy, UnsupportedTierPolicy)
{
	const long double base	   = 2.0L;
	const long double exponent = 3.0L;

	if (ccm::_internal::config::reduced_precision_powl_fallback_enabled())
	{
		const auto path = classify_powl_gen_path(base, exponent);
		EXPECT_TRUE(path == PowlImplementationPath::UnknownReducedPrecisionFallback);
		EXPECT_TRUE(powl_path_is_reduced_precision(path));
	}
	else
	{
		const auto path = classify_powl_gen_path(base, exponent);
		EXPECT_TRUE(path == PowlImplementationPath::UnknownUnsupported);
		EXPECT_TRUE(std::isnan(ccm::_internal::gen::pow_gen(base, exponent)));
	}
}
#endif

#if !defined(CCM_CONFIG_DISABLE_REDUCED_PRECISION_POWL) && defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT80)
TEST(PowlFallbackPolicyCompat, Ld80GeneralStillUsesNativeKernelWhenFallbackEnabled)
{
	ExpectPath(3.0L, 0.25L, PowlImplementationPath::Ld80GeneralFinite);
	EXPECT_FALSE(powl_path_is_reduced_precision(classify_powl_gen_path(3.0L, 0.25L)));
}
#endif

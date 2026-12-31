/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "ccmath/math/power/__pow/kernel.hpp"
#include "powl_ld80_fixture.hpp"
#include "utils/fenv_fixture.hpp"
#include "utils/test_runtime.hpp"
#include "utils/ulp_suite.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <ios>
#include <limits>

using PowlLd80GeneralFinite = ccm::test::PowlLd80;

TEST_F(PowlLd80GeneralFinite, NearOneAndPowerOfTwo)
{
	ExpectPowlMatchesStd(1.0001L, 2.0L);
	ExpectPowlMatchesStd(0.9999L, -1.5L);
	ExpectPowlMatchesStd(2.0L, 0.5L);
	ExpectPowlMatchesStd(2.0L, -0.25L);
	ExpectPowlMatchesStd(8.0L, 1.0L / 3.0L);
}

TEST_F(PowlLd80GeneralFinite, AdjacentToOne)
{
	const ccm::test::ScopedRoundingMode nearest(FE_TONEAREST);
	if (!nearest.active())
	{
		GTEST_SKIP() << "nearest-even rounding is unavailable";
	}

	const long double below = ccm::test::runtime_value(std::nextafter(1.0L, 0.0L));
	EXPECT_EQ(ccm::_internal::gen::pow_gen(below, 0.5L), below);
	EXPECT_EQ(ccm::_internal::gen::pow_gen(below, 1.5L), below);

	const long double above = ccm::test::runtime_value(std::nextafter(1.0L, 2.0L));
	EXPECT_EQ(ccm::_internal::gen::pow_gen(above, 0.5L), 1.0L);

	const long double expected = std::ldexp(0x2.b7a74a79effa96cp0L, -11820);
	EXPECT_EQ(ccm::_internal::gen::pow_gen(below, 0x1p77L), expected); // Near exp(-8192).

#ifdef CCM_TYPES_LONG_DOUBLE_IS_FLOAT80
	constexpr long double predecessor = 0xf.fffffffffffffffp-4L;
	static_assert(ccm::_internal::gen::pow_gen(predecessor, 0.5L) == predecessor);
	static_assert(ccm::_internal::gen::pow_gen(predecessor, 0x1p77L) == 0x2.b7a74a79effa96cp-11820L);
#endif
}

TEST_F(PowlLd80GeneralFinite, NearOneRoundsToMinSubnormal)
{
	const ccm::test::ScopedRoundingMode nearest(FE_TONEAREST);
	if (!nearest.active())
	{
		GTEST_SKIP() << "nearest-even rounding is unavailable";
	}

	const long double base = ccm::test::runtime_value(0xf.ep-4L);
	EXPECT_EQ(ccm::_internal::gen::pow_gen(base, 0xb.168e1e3e1157e1ap+17L), std::numeric_limits<long double>::denorm_min()); // Just above the least subnormal.

	const long double above = ccm::test::runtime_value(0x8.000000000000006p-3L);
	EXPECT_EQ(ccm::_internal::gen::pow_gen(above, -0xe.d7d53540d2e4e3dp+70L), std::numeric_limits<long double>::denorm_min()); // Just above the tie at zero.

	const long double above_midpoint_base = ccm::test::runtime_value(0x8.5ffffffffffffffp-3L);
	EXPECT_EQ(ccm::_internal::gen::pow_gen(above_midpoint_base, -0xf.30362480e19a791p+14L),
			  std::numeric_limits<long double>::denorm_min()); // Within 2^-65 ULP of the tie.
}

TEST_F(PowlLd80GeneralFinite, ModerateExponentRange)
{
	ExpectPowlMatchesStd(1.5L, 10.0L);
	ExpectPowlMatchesStd(0.75L, -12.0L);
	ExpectPowlMatchesStd(3.14159265358979323846L, 2.71828182845904523536L);
}

TEST_F(PowlLd80GeneralFinite, LargeAndSmallMagnitude)
{
	ExpectPowlMatchesStd(1.0000000000001L, 1000.0L);
	ExpectPowlMatchesStd(1.0000000000001L, -1000.0L);
	ExpectPowlMatchesStd(0x1.0p-20L, 0.125L); // Exact exponent -5/2.
}

TEST_F(PowlLd80GeneralFinite, RandomFinitePositiveBase)
{
	struct PowlCase
	{
		long double base, exponent, significand;
		int scale;
	};

	constexpr PowlCase cases[] = {
		{0xa.9994ea554c92fc8p26L, 0x9.77839148dc0278p5L, 0x1.2b6eb857c25d68fap0L, 8908},
		{0x9.e011377d75d7b66p22L, -0xc.7bfd785a7fd01a5p5L, 0x8.e91a5bfb089d825p0L, -10112},
		{0x8.9fe11933d4a1cb5p25L, -0x8.7375d2901e8fda4p5L, 0x5.e7aca26ee7e42488p0L, -7604},
		{0xd.c99ab7d7bb1b762p26L, -0x8.edc797db7eeb7b8p5L, 0x3.309ecb6c8c68b768p0L, -8512},
		{0xa.fbea45c48573453p26L, -0xa.a698625db5fe32cp4L, 0x1.14544f26d4795692p0L, -5020},
		{0x9.95bd707641b98adp26L, -0x8.eafabfabdf2c9d6p5L, 0x3.7173cfe837fc833p0L, -8352},
	};

	for (const auto & c : cases)
	{
		SCOPED_TRACE(::testing::Message() << std::hexfloat << c.base << " ^ " << c.exponent);
		ccm::test::ExpectSameFloatingAsStd(ccm::_internal::gen::pow_gen(c.base, c.exponent), std::ldexp(c.significand, c.scale));
	}
}

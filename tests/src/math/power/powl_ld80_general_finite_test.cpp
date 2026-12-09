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
#include "ccmath/ccmath.hpp"
#include "ccmath/math/power/__pow/kernel.hpp"
#include "utils/ulp_suite.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <ios>
#include <limits>

namespace
{
#define REQUIRE_POWL_LD80()                                                                                                                                    \
	do                                                                                                                                                         \
	{                                                                                                                                                          \
		if (ccm::_internal::config::detect_long_double_format() != ccm::_internal::config::LongDoubleFormat::eX87Extended)                                     \
		{                                                                                                                                                      \
			GTEST_SKIP() << "x87 80-bit long double required";                                                                                                 \
		}                                                                                                                                                      \
	} while (false)

	void ExpectPowlMatchesStd(long double base, long double exponent, CCM_TEST_CALLER)
	{
		SCOPED_TRACE(::testing::Message() << std::hexfloat << "backend=pow_gen base=" << base << " exponent=" << exponent << CCM_TEST_TRACE_CALLER);
		const long double actual   = ccm::_internal::gen::pow_gen(base, exponent);
		const long double expected = std::pow(base, exponent);
		if (std::isnan(expected))
		{
			EXPECT_TRUE(std::isnan(actual));
			return;
		}
		ccm::test::ExpectSameFloatingAsStd(actual, expected);
	}
} // namespace

TEST(PowlLd80GeneralFinite, NearOneAndPowerOfTwo)
{
	REQUIRE_POWL_LD80();

	ExpectPowlMatchesStd(1.0001L, 2.0L);
	ExpectPowlMatchesStd(0.9999L, -1.5L);
	ExpectPowlMatchesStd(2.0L, 0.5L);
	ExpectPowlMatchesStd(2.0L, -0.25L);
	ExpectPowlMatchesStd(8.0L, 1.0L / 3.0L);
}

TEST(PowlLd80GeneralFinite, ModerateExponentRange)
{
	REQUIRE_POWL_LD80();

	ExpectPowlMatchesStd(1.5L, 10.0L);
	ExpectPowlMatchesStd(0.75L, -12.0L);
	ExpectPowlMatchesStd(3.14159265358979323846L, 2.71828182845904523536L);
}

TEST(PowlLd80GeneralFinite, LargeAndSmallMagnitude)
{
	REQUIRE_POWL_LD80();

	ExpectPowlMatchesStd(1.0000000000001L, 1000.0L);
	ExpectPowlMatchesStd(1.0000000000001L, -1000.0L);
	ExpectPowlMatchesStd(0x1.0p-20L, 0.125L);
}

TEST(PowlLd80GeneralFinite, RandomFinitePositiveBase)
{
	REQUIRE_POWL_LD80();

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

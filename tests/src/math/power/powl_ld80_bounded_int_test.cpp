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
#include "utils/ulp_suite.hpp"

#include <gtest/gtest.h>

#include <cmath>

using PowlLd80BoundedInt = ccm::test::PowlLd80;

TEST_F(PowlLd80BoundedInt, SmallPositiveIntegerExponents)
{
	EXPECT_EQ(ccm::_internal::gen::pow_gen(2.0L, 10.0L), 1024.0L);
	EXPECT_EQ(ccm::_internal::gen::pow_gen(3.0L, 4.0L), 81.0L);
	EXPECT_EQ(ccm::_internal::gen::pow_gen(5.0L, 0.0L), 1.0L);
	EXPECT_EQ(ccm::_internal::gen::pow_gen(-1.0L, 4.0L), 1.0L);
	EXPECT_EQ(ccm::_internal::gen::pow_gen(-1.0L, 3.0L), -1.0L);
}

TEST_F(PowlLd80BoundedInt, NegativeIntegerExponents)
{
	ExpectPowlMatchesStd(2.0L, -3.0L);
	ExpectPowlMatchesStd(4.0L, -2.0L);
	ExpectPowlMatchesStd(-2.0L, -3.0L);
}

TEST_F(PowlLd80BoundedInt, LargeRepresentableIntegerExponent)
{
	const long double exponent = 0x1.0p40L;
	ExpectPowlMatchesStd(1.0001L, exponent);
	ExpectPowlMatchesStd(1.0001L, -exponent);
}

TEST_F(PowlLd80BoundedInt, OverflowAndUnderflowSamples)
{
	using ccm::_internal::gen::pow_gen;
	ccm::test::ExpectSameFloatingAsStd(pow_gen(10.0L, 1000.0L), std::ldexp(0x3.ce36c7e774f6b014p0L, 3320));
	ccm::test::ExpectSameFloatingAsStd(pow_gen(0.1L, 1000.0L), std::ldexp(0x4.34548c4544f0a75p0L, -3324));
	ccm::test::ExpectSameFloatingAsStd(pow_gen(10.0L, -1000.0L), std::ldexp(0x4.34548c4544f0a338p0L, -3324));
}

TEST_F(PowlLd80BoundedInt, SignedZeroResults)
{
	EXPECT_EQ(ccm::_internal::gen::pow_gen(-1.0L, 0.0L), 1.0L);
	EXPECT_EQ(std::signbit(ccm::_internal::gen::pow_gen(-0.0L, 3.0L)), true);
	EXPECT_EQ(std::signbit(ccm::_internal::gen::pow_gen(-0.0L, 2.0L)), false);
}

/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "ccmath/__internal/support/fp/fp_bits.hpp"
#include "ccmath/math/compare/signbit.hpp"
#include "utils/fenv_fixture.hpp"

#include <gtest/gtest.h>

#include <cfenv> // IWYU pragma: keep
#include <cmath>
#include <limits>

TEST(CcmathCompareTests, SignbitOfSignalingNaN)
{
	using Bits				  = ccm::_internal::support::fp::FPBits<double>;
	constexpr double negative = Bits::signaling_nan(ccm::_internal::types::Sign::NEG, 1).get_val();
	static_assert(ccm::signbit(negative));

	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());
	volatile double input = negative;
	ASSERT_TRUE(ccm::test::ClearFenvExceptions());
	const bool sign = ccm::signbit(input);
	EXPECT_EQ(ccm::test::CurrentFenvExceptions() & FE_INVALID, 0);
	EXPECT_TRUE(sign);
}

TEST(CcmathCompareTests, Signbit)
{
	// Test that signbit is static_assert-able
	static_assert(!ccm::signbit(1.0), "signbit has failed testing that it is static_assert-able!");

	// MSVC has issues when std::signbit is called using an integer due to ambiguity
	EXPECT_EQ(ccm::signbit(1.0), std::signbit(1.0));
	EXPECT_EQ(ccm::signbit(-1.0), std::signbit(-1.0));
	EXPECT_EQ(ccm::signbit(0.0), std::signbit(0.0));
	EXPECT_EQ(ccm::signbit(-0.0), std::signbit(-0.0));
	EXPECT_EQ(ccm::signbit(std::numeric_limits<double>::infinity()), std::signbit(std::numeric_limits<double>::infinity()));
	EXPECT_EQ(ccm::signbit(-std::numeric_limits<double>::infinity()), std::signbit(-std::numeric_limits<double>::infinity()));
	EXPECT_EQ(ccm::signbit(std::numeric_limits<double>::quiet_NaN()), std::signbit(std::numeric_limits<double>::quiet_NaN()));
	EXPECT_EQ(ccm::signbit(-std::numeric_limits<double>::quiet_NaN()), std::signbit(-std::numeric_limits<double>::quiet_NaN()));
}

TEST(CcmathCompareTests, SignbitLongDouble)
{
	// The sign bit of an 80-bit long double lives at bit 79 of the bit_cast representation, not
	// at bit 63 (the explicit integer bit). Zero, NaN and infinity take the bit_cast path that
	// reads sign_mask_v, so they regress if that mask points at the wrong bit.
	EXPECT_EQ(ccm::signbit(1.0L), std::signbit(1.0L));
	EXPECT_EQ(ccm::signbit(-1.0L), std::signbit(-1.0L));
	EXPECT_EQ(ccm::signbit(0.0L), std::signbit(0.0L));
	EXPECT_EQ(ccm::signbit(-0.0L), std::signbit(-0.0L));
	EXPECT_EQ(ccm::signbit(std::numeric_limits<long double>::infinity()), std::signbit(std::numeric_limits<long double>::infinity()));
	EXPECT_EQ(ccm::signbit(-std::numeric_limits<long double>::infinity()), std::signbit(-std::numeric_limits<long double>::infinity()));
	EXPECT_EQ(ccm::signbit(std::numeric_limits<long double>::quiet_NaN()), std::signbit(std::numeric_limits<long double>::quiet_NaN()));
	EXPECT_EQ(ccm::signbit(-std::numeric_limits<long double>::quiet_NaN()), std::signbit(-std::numeric_limits<long double>::quiet_NaN()));
	EXPECT_EQ(ccm::signbit(std::numeric_limits<long double>::denorm_min()), std::signbit(std::numeric_limits<long double>::denorm_min()));
	EXPECT_EQ(ccm::signbit(-std::numeric_limits<long double>::denorm_min()), std::signbit(-std::numeric_limits<long double>::denorm_min()));
}

/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include <gtest/gtest.h>

#include <ccmath/ext/delta_angle.hpp>
#include <ccmath/math/compare/signbit.hpp>
#include <ccmath/math/fmanip/nextafter.hpp>
#include <ccmath/math/numbers.hpp>

#include <limits>

TEST(CcmathExtDeltaAngleTest, Smoke)
{
	constexpr double pi = ccm::numbers::pi_v<double>;

	static_assert(ccm::ext::delta_angle(0.0, pi / 2) == pi / 2);
	static_assert(ccm::ext::delta_angle(0.0, 2.0 * pi) == 0.0);
	static_assert(ccm::ext::delta_angle(0.0, pi) == pi);

	EXPECT_DOUBLE_EQ(ccm::ext::delta_angle(0.0, pi), pi);
	EXPECT_DOUBLE_EQ(ccm::ext::delta_angle(0.0, 1.5 * pi), -0.5 * pi);
}

TEST(CcmathExtDeltaAngleTest, HalfTurnAfterReduction)
{
	constexpr double pi	   = ccm::numbers::pi_v<double>;
	constexpr double angle = 3 * pi; // Nearest-even reduction gives -pi.
	static_assert(ccm::ext::delta_angle(0.0, angle) == pi);

	const double below = ccm::nextafter(angle, 0.0);
	const double above = ccm::nextafter(angle, 4 * pi);
	EXPECT_EQ(ccm::ext::delta_angle(0.0, below), below - 2 * pi);
	EXPECT_EQ(ccm::ext::delta_angle(0.0, angle), pi);
	EXPECT_EQ(ccm::ext::delta_angle(0.0, above), above - 4 * pi);
}

TEST(CcmathExtDeltaAngleTest, SmallNegativeRotation)
{
	constexpr double tiny = std::numeric_limits<double>::denorm_min();
	static_assert(ccm::ext::delta_angle(0.0, -tiny) == -tiny);
	static_assert(ccm::ext::delta_angle(0.0, -0x1p-60) == -0x1p-60);
	static_assert(ccm::ext::delta_angle(0.0f, -0x1p-30f) == -0x1p-30);
	constexpr double pi = ccm::numbers::pi_v<double>;
	static_assert(ccm::ext::delta_angle(0.0, -pi) == pi);
	const double interior = ccm::nextafter(-pi, 0.0);
	const double exterior = ccm::nextafter(-pi, -2 * pi);
	EXPECT_EQ(ccm::ext::delta_angle(0.0, interior), interior);
	EXPECT_EQ(ccm::ext::delta_angle(0.0, exterior), exterior + 2 * pi);
	EXPECT_FALSE(ccm::signbit(ccm::ext::delta_angle(0.0, -0.)));
	EXPECT_FALSE(ccm::signbit(ccm::ext::delta_angle(0.0, -4 * pi)));
}

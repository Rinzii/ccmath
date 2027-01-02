/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "utils/std_compare.hpp"
#include "utils/test_runtime.hpp"

#include <gtest/gtest.h>

#include <ccmath/ccmath.hpp>

#include <cmath>
#include <type_traits>

TEST(CcmathBasicTests, Min)
{
	// Verify that ccm::min works with static_assert
	static_assert(ccm::min(1, 2) == 1, "min has failed testing that it is static_assert-able!");
	static_assert(std::is_same_v<decltype(ccm::min(2, 1.5F)), float>);
	static_assert(std::is_same_v<decltype(ccm::fmin(2, 1.5F)), double>);
	static_assert(std::is_same_v<decltype(ccm::fmin(1, 2)), double>);
	static_assert(ccm::min(2, 1.5) == 1.5);
	static_assert(ccm::fmin(16777217, 16777218.0F) == 16777217.0);

	// Test the ccm::abs function against std::abs
	ccm::test::ExpectSameAsStd(ccm::min(1, 2), std::min(1, 2));
	ccm::test::ExpectSameAsStd(ccm::min(2, 1), std::min(2, 1));
	ccm::test::ExpectSameAsStd(ccm::min(1, 1), std::min(1, 1));
	ccm::test::ExpectSameAsStd(ccm::min(0, 0), std::min(0, 0));
	ccm::test::ExpectSameAsStd(ccm::min(-1, 0), std::min(-1, 0));
	ccm::test::ExpectSameAsStd(ccm::min(0, -1), std::min(0, -1));
	ccm::test::ExpectSameAsStd(ccm::min(-1, -1), std::min(-1, -1));

	// now floats
	ccm::test::ExpectSameAsStd(ccm::min(1.0F, 2.0F), std::min(1.0F, 2.0F));
	ccm::test::ExpectSameAsStd(ccm::min(2.0F, 1.0F), std::min(2.0F, 1.0F));
	ccm::test::ExpectSameAsStd(ccm::min(1.0F, 1.0F), std::min(1.0F, 1.0F));
	ccm::test::ExpectSameAsStd(ccm::min(0.0F, 0.0F), std::min(0.0F, 0.0F));
	ccm::test::ExpectSameAsStd(ccm::min(-1.0F, 0.0F), std::min(-1.0F, 0.0F));
	ccm::test::ExpectSameAsStd(ccm::min(0.0F, -1.0F), std::min(0.0F, -1.0F));
	ccm::test::ExpectSameAsStd(ccm::min(-1.0F, -1.0F), std::min(-1.0F, -1.0F));

	// Mixed integer and floating-point arguments.
	ccm::test::ExpectSameAsStd(ccm::fmin(1, 2.0F), std::fmin(1, 2.0F));
	ccm::test::ExpectSameAsStd(ccm::fmin(2.0F, 1), std::fmin(2.0F, 1));
	ccm::test::ExpectSameAsStd(ccm::fmin(1, 1.0F), std::fmin(1, 1.0F));
	ccm::test::ExpectSameAsStd(ccm::fmin(0.0F, 0), std::fmin(0.0F, 0));
	ccm::test::ExpectSameAsStd(ccm::fmin(-1, 0.0F), std::fmin(-1, 0.0F));
	ccm::test::ExpectSameAsStd(ccm::fmin(0.0F, -1), std::fmin(0.0F, -1));
	ccm::test::ExpectSameAsStd(ccm::fmin(-1.0F, -1), std::fmin(-1.0F, -1));
}

#ifdef CCM_CONFIG_DETERMINISTIC
TEST(CcmathBasicTests, MinDeterministicSignedZero)
{
	const auto check = [](auto x, auto y, bool negative)
	{
		x = ccm::test::runtime_value(x);
		y = ccm::test::runtime_value(y);
		ccm::test::ExpectSignedZero(ccm::min(x, y), negative);
		ccm::test::ExpectSignedZero(ccm::fmin(x, y), negative);
	};

	check(0.0F, -0.0F, true);
	check(-0.0F, 0.0F, true);
	check(0.0F, 0.0F, false);
	check(-0.0F, -0.0F, true);
	check(0.0, -0.0, true);
	check(-0.0, 0.0, true);
	check(0.0, 0.0, false);
	check(-0.0, -0.0, true);
}
#endif

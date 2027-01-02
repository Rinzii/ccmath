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
#include <limits>
#include <type_traits>

TEST(CcmathBasicTests, Fmax)
{
	// Test that fmax works with static_assert
	static_assert(ccm::max(1.0, 2.0) == 2, "max has failed testing that it is static_assert-able!");
	static_assert(std::is_same_v<decltype(ccm::max(1.0F, 2)), float>);
	static_assert(std::is_same_v<decltype(ccm::fmax(1.0F, 2)), double>);
	static_assert(std::is_same_v<decltype(ccm::fmax(1, 2)), double>);
	static_assert(ccm::fmax(1, 2) == 2.0);
	static_assert(ccm::fmax(16777216.0F, 16777217) == 16777217.0);

	const auto ccm_fmax_double = [](double x, double y)
	{
		return ccm::fmax(x, y);
	};

	ccm::test::ExpectBinaryMatchesStd(1.0, 2.0, ccm_fmax_double, static_cast<double (*)(double, double)>(std::fmax));
	ccm::test::ExpectBinaryMatchesStd(2.0, 1.0, ccm_fmax_double, static_cast<double (*)(double, double)>(std::fmax));
	ccm::test::ExpectBinaryMatchesStd(1.0, 1.0, ccm_fmax_double, static_cast<double (*)(double, double)>(std::fmax));
	ccm::test::ExpectBinaryMatchesStd(std::numeric_limits<double>::infinity(), 1.0, ccm_fmax_double, static_cast<double (*)(double, double)>(std::fmax));
	ccm::test::ExpectBinaryMatchesStd(1.0, std::numeric_limits<double>::infinity(), ccm_fmax_double, static_cast<double (*)(double, double)>(std::fmax));
	ccm::test::ExpectBinaryMatchesStd(std::numeric_limits<double>::quiet_NaN(), 1.0, ccm_fmax_double, static_cast<double (*)(double, double)>(std::fmax));
	ccm::test::ExpectBinaryMatchesStd(1.0, std::numeric_limits<double>::quiet_NaN(), ccm_fmax_double, static_cast<double (*)(double, double)>(std::fmax));
	ccm::test::ExpectBinaryMatchesStd(std::numeric_limits<double>::quiet_NaN(),
									  std::numeric_limits<double>::quiet_NaN(),
									  ccm_fmax_double,
									  static_cast<double (*)(double, double)>(std::fmax));
}

#ifdef CCM_CONFIG_DETERMINISTIC
TEST(CcmathBasicTests, MaxDeterministicSignedZero)
{
	const auto check = [](auto x, auto y, bool negative)
	{
		x = ccm::test::runtime_value(x);
		y = ccm::test::runtime_value(y);
		ccm::test::ExpectSignedZero(ccm::max(x, y), negative);
		ccm::test::ExpectSignedZero(ccm::fmax(x, y), negative);
	};

	check(0.0F, -0.0F, false);
	check(-0.0F, 0.0F, false);
	check(0.0F, 0.0F, false);
	check(-0.0F, -0.0F, true);
	check(0.0, -0.0, false);
	check(-0.0, 0.0, false);
	check(0.0, 0.0, false);
	check(-0.0, -0.0, true);
}
#endif

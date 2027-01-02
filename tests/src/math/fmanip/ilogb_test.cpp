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
#include "utils/math_samples.hpp"
#include "utils/std_compare.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <cstdlib>
#include <limits>
#include <type_traits>

TEST(CcmathFmanipTests, ILogbMatchesStdDouble)
{
	for (double input : ccm::test::samples::kIlogbProbeDouble)
	{
		SCOPED_TRACE(input);
		EXPECT_EQ(ccm::ilogb(input), input == 0 ? ccm::ilogb_zero : std::ilogb(input));
	}
}

TEST(CcmathFmanipTests, ILogbMatchesStdFloat)
{
	for (float input : ccm::test::samples::kIlogbProbeFloat)
	{
		SCOPED_TRACE(input);
		EXPECT_EQ(ccm::ilogb(input), input == 0 ? ccm::ilogb_zero : std::ilogb(input));
	}
}

TEST(CcmathFmanipTests, ILogbSpecialValues)
{
#ifdef CCM_CONFIG_DETERMINISTIC
	static_assert(ccm::ilogb_zero == std::numeric_limits<int>::min());
	static_assert(ccm::ilogb_nan == std::numeric_limits<int>::min());
#else
	static_assert(ccm::ilogb_zero == FP_ILOGB0);
	static_assert(ccm::ilogb_nan == FP_ILOGBNAN);
#endif
	static_assert(ccm::ilogb_infinite == std::numeric_limits<int>::max());

	EXPECT_EQ(ccm::ilogb(std::numeric_limits<double>::quiet_NaN()), ccm::ilogb_nan);
	EXPECT_EQ(ccm::ilogb(std::numeric_limits<double>::infinity()), ccm::ilogb_infinite);
	EXPECT_EQ(ccm::ilogb(-std::numeric_limits<double>::infinity()), ccm::ilogb_infinite);
	EXPECT_EQ(ccm::ilogb(0.0), ccm::ilogb_zero);
	EXPECT_EQ(ccm::ilogb(-0.0), ccm::ilogb_zero);
	EXPECT_EQ(ccm::ilogbf(-0.0F), ccm::ilogb_zero);
	EXPECT_EQ(ccm::ilogbl(std::numeric_limits<long double>::quiet_NaN()), ccm::ilogb_nan);
}

TEST(CcmathFmanipTests, ILogbInteger)
{
	static_assert(std::is_same_v<decltype(ccm::ilogb(-12)), int>);
	static_assert(ccm::ilogb(-12) == 3);

	const auto largest = std::numeric_limits<unsigned long long>::max();
	EXPECT_EQ(ccm::ilogb(largest), ccm::ilogb(static_cast<double>(largest)));
}

TEST(CcmathFmanipTests, ILogbTypedAliases)
{
	EXPECT_EQ(ccm::ilogbf(8.0F), ccm::ilogb(8.0F));
	EXPECT_EQ(ccm::ilogbl(8.0L), ccm::ilogb(8.0L));
}

TEST(CcmathFmanipTests, ILogbSubnormalExponent)
{
	const double denorm = std::numeric_limits<double>::denorm_min();
	EXPECT_EQ(ccm::ilogb(denorm), std::ilogb(denorm));
	EXPECT_EQ(ccm::ilogb(-denorm), std::ilogb(-denorm));
}

TEST(CcmathFmanipTests, ILogbCompileTime)
{
	static_assert(ccm::ilogb(8.0) == 3);
	static_assert(ccm::ilogb(0.125) == -3);
}

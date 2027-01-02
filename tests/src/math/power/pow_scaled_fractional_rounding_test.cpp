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
#include "utils/fenv_fixture.hpp"
#include "utils/test_runtime.hpp"

#include <gtest/gtest.h>

#include <cfenv>

TEST(CcmathPowCorrectRounding, ScaledFractionalSeedAndNeighboringBases)
{
	struct Case
	{
		double x, y, nearest, down, up;
	};

	// Exact integer comparisons of r^32 with x^33 (or of r^32 * x^33 with 1) give the endpoints and midpoint decisions.
	constexpr Case cases[] = {
		{0x1.71cbd30efdec6p-800, 0x1.08p+0, 0x1.76121d2114f3dp-825, 0x1.76121d2114f3dp-825, 0x1.76121d2114f3ep-825},
		{0x1.71cbd30efdec7p-800, 0x1.08p+0, 0x1.76121d2114f3ep-825, 0x1.76121d2114f3ep-825, 0x1.76121d2114f3fp-825},
		{0x1.71cbd30efdec8p-800, 0x1.08p+0, 0x1.76121d2114f40p-825, 0x1.76121d2114f3fp-825, 0x1.76121d2114f40p-825},
		{0x1.b2d7e03c01583p-800, -0x1.08p+0, 0x1.28795f7a0f5f8p+824, 0x1.28795f7a0f5f7p+824, 0x1.28795f7a0f5f8p+824},
		{0x1.b2d7e03c01584p-800, -0x1.08p+0, 0x1.28795f7a0f5f7p+824, 0x1.28795f7a0f5f6p+824, 0x1.28795f7a0f5f7p+824},
		{0x1.b2d7e03c01585p-800, -0x1.08p+0, 0x1.28795f7a0f5f6p+824, 0x1.28795f7a0f5f6p+824, 0x1.28795f7a0f5f7p+824},
	};

	for (const int mode : ccm::test::kStdRoundingModes)
	{
#ifdef CCM_CONFIG_DISABLE_FENV
		if (mode != FE_TONEAREST)
		{
			continue;
		}
#endif
		const ccm::test::ScopedRoundingMode rounding(mode);
		if (!rounding.active())
		{
			GTEST_SKIP() << "Cannot set " << ccm::test::RoundingModeName(mode);
		}

		SCOPED_TRACE(ccm::test::RoundingModeName(mode));

		for (const auto & c : cases)
		{
			SCOPED_TRACE(c.x);
			const double got = ccm::_internal::gen::pow_gen<double>(ccm::test::runtime_value(c.x), ccm::test::runtime_value(c.y));
			EXPECT_EQ(got, mode == FE_TONEAREST ? c.nearest : mode == FE_UPWARD ? c.up : c.down);
		}
	}
}

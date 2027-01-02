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

#include <cerrno>
#include <cfenv>
#include <ios>

TEST(CcmathPowExactSubnormal, PreservesCallerStateOnlyForExactResults)
{
	using ccm::_internal::gen::pow_gen;
	constexpr double unit = 0x1p-1074;
	static_assert(pow_gen(0x1p-716, 1.5) == unit);
	static_assert(pow_gen(-0x1.8p-357, 3.0) == -27 * unit);

	struct Case
	{
		double x, y, nearest, down, up;
		bool exact;
	};

	// Adjacent bases and exponents straddle one unit without reaching either midpoint.
	constexpr Case cases[] = {
		{0x1p-716, 1.5, unit, unit, unit, true},
		{0x1.2p-713, 1.5, 27 * unit, 27 * unit, 27 * unit, true},

		// (165139^2 * 2^-716)^(3/2) = 165139^3 subnormal units, with only 18 trailing zero bits in the base.
		{0x1.965e2fda4p-682, 1.5, 0x0.fffe5de39c1cbp-1022, 0x0.fffe5de39c1cbp-1022, 0x0.fffe5de39c1cbp-1022, true},
		{-0x1.8p-357, 3.0, -27 * unit, -27 * unit, -27 * unit, true},
		{0x1p716, -1.5, unit, unit, unit, true},
		{0x1p-816, 1.3125, 8 * unit, 8 * unit, 8 * unit, true},
		{-2.0, -1073.0, -2 * unit, -2 * unit, -2 * unit, true},
		{-0.5, 1074.0, unit, unit, unit, true},
		{0x1.fffffffffffffp-717, 1.5, unit, 0.0, unit, false},
		{0x1.0000000000001p-716, 1.5, unit, unit, 2 * unit, false},
		{0x1.4p-716, 1.5, unit, unit, 2 * unit, false},
		{0x1p-716, 0x1.8000000000001p0, unit, 0.0, unit, false},
		{0x1p-716, 0x1.7ffffffffffffp0, unit, unit, 2 * unit, false},
		{0.5, 1075.0, 0.0, 0.0, unit, false},
	};

	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());
	ccm::test::ForEachRoundingModeOrSkip(
		[&](int mode)
		{
#ifdef CCM_CONFIG_DISABLE_FENV
			if (mode != FE_TONEAREST)
			{
				return;
			}
#endif
			for (const auto & c : cases)
			{
				SCOPED_TRACE(::testing::Message() << std::hexfloat << "x=" << c.x << " y=" << c.y);
				ASSERT_TRUE(ccm::test::ClearFenvExceptions());
				ASSERT_EQ(std::feraiseexcept(FE_DIVBYZERO), 0);
				const int saved_errno  = errno;
				errno				   = EDOM;
				const double result	   = pow_gen(ccm::test::runtime_value(c.x), ccm::test::runtime_value(c.y));
				const int result_errno = errno;
				const int flags		   = ccm::test::CurrentFenvExceptions();
				errno				   = saved_errno;

				EXPECT_EQ(result, mode == FE_TONEAREST ? c.nearest : mode == FE_UPWARD ? c.up : c.down);
				using namespace ccm::_internal::support::fenv;
				const bool reports_errno = (ccm_math_err_handling() & get_mode(ccm_math_err_mode::eErrno)) != 0;
				EXPECT_EQ(result_errno, !c.exact && reports_errno ? ERANGE : EDOM);
				if (c.exact || (ccm_math_err_handling() & get_mode(ccm_math_err_mode::eErrnoExcept)) != 0)
				{
					constexpr int ieee_exceptions = FE_INVALID | FE_DIVBYZERO | FE_OVERFLOW | FE_UNDERFLOW | FE_INEXACT;
					EXPECT_EQ(c.exact ? flags : flags & ieee_exceptions, FE_DIVBYZERO | (c.exact ? 0 : FE_UNDERFLOW | FE_INEXACT));
				}
			}
		});
}

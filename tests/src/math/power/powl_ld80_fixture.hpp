/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#pragma once

#include "ccmath/__internal/config/long_double_format.hpp"
#include "ccmath/math/power/__pow/kernel.hpp"
#include "utils/ulp_suite.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <ios>

namespace ccm::test
{
	class PowlLd80 : public ::testing::Test
	{
	protected:
		void SetUp() override
		{
			if (_internal::config::detect_long_double_format() != _internal::config::LongDoubleFormat::eX87Extended)
			{
				GTEST_SKIP() << "x87 80-bit long double required";
			}
		}

		static void ExpectPowlMatchesStd(long double base, long double exponent, CCM_TEST_CALLER)
		{
			SCOPED_TRACE(::testing::Message() << std::hexfloat << "backend=pow_gen base=" << base << " exponent=" << exponent << CCM_TEST_TRACE_CALLER);
			const long double actual   = _internal::gen::pow_gen(base, exponent);
			const long double expected = std::pow(base, exponent);
			ExpectSameFloatingAsStd(actual, expected);
		}
	};
} // namespace ccm::test

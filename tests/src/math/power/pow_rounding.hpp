/* SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception */
#pragma once

#include "ccmath/__internal/support/fp/fp_bits.hpp"
#include "ccmath/math/power/pow.hpp"
#include "utils/test_runtime.hpp"

#include <gtest/gtest.h>

#include <cfenv>
#include <cmath>

namespace ccm::test
{
	inline void ExpectPowRounding(double base, double exponent, int mode, double expected, double down, double up)
	{
		using Bits	   = _internal::support::fp::FPBits<double>;
		const double x = runtime_value(base);
		const double y = runtime_value(exponent);
		EXPECT_EQ(Bits(_internal::gen::pow_gen(x, y)).uintval(), Bits(expected).uintval());

		const auto result = Bits(ccm::pow(x, y)).uintval();
		EXPECT_EQ(std::fegetround(), mode);
		EXPECT_TRUE(result == Bits(down).uintval() || result == Bits(up).uintval());
		EXPECT_EQ(result, Bits(expected).uintval());
	}
} // namespace ccm::test

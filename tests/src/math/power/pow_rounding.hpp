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
#if defined(CCM_CONFIG_DETERMINISTIC) || defined(CCM_CONFIG_ENFORCE_COMPILE_TIME_MATH)
		constexpr bool use_builtin = false;
#else
		constexpr bool use_builtin = _internal::builtin::has_runtime_pow<double> && _internal::support::fenv::is_errno_enabled();
#endif
		if (use_builtin && mode == FE_TONEAREST && !_internal::rt::pow_needs_near_one_kernel(x, y))
		{
			const auto platform = Bits(std::pow(x, y)).uintval();
			EXPECT_TRUE(platform == Bits(down).uintval() || platform == Bits(up).uintval());
			EXPECT_EQ(result, platform);
			return;
		}
		EXPECT_EQ(result, Bits(expected).uintval());
	}
} // namespace ccm::test

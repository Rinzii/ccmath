/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "ccmath/math/expo/log.hpp"
#include "ccmath/math/power/pow.hpp"
#include "utils/fenv_fixture.hpp"

#include <gtest/gtest.h>

#include <cerrno>
#include <limits>

namespace
{
	struct Power
	{
		double base, exponent;
	};

	constexpr Power powers[] = {{2.0, 3.0}, {0.0, -3.0}, {-2.0, 0.5}, {0x1p-716, 1.5}, {0x1.0000000000001p-716, 1.5}, {0x1p-1024, -1.0}};

	// The first overload is viable only if this particular call is a constant expression.
	template <unsigned I, bool = (ccm::pow(powers[I].base, powers[I].exponent) == 0.0)>
	constexpr bool can_evaluate_pow(int)
	{
		return true;
	}

	template <unsigned I>
	constexpr bool can_evaluate_pow(...)
	{
		return false;
	}
} // namespace

TEST(CcmathConstexprErrno, PowerDependsOnTheArguments)
{
#ifdef CCM_CONFIG_DISABLE_PERMISSIVE_ERRNO_CONSTANTS
	constexpr bool skip_errno = false;
#else
	constexpr bool skip_errno = true;
#endif
	static_assert(can_evaluate_pow<0>(0));
	static_assert(can_evaluate_pow<1>(0) == skip_errno);
	static_assert(can_evaluate_pow<2>(0) == skip_errno);

	// These round to the same subnormal in round-to-nearest. Only the second reports underflow.
	static_assert(can_evaluate_pow<3>(0));
	static_assert(can_evaluate_pow<4>(0) == skip_errno);
	static_assert(can_evaluate_pow<5>(0) == skip_errno);
	static_assert(ccm::pow(0x1p-716, 1.5) == 0x1p-1074);
#if defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT80) || defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT128)
	static_assert(ccm::powl(0x3p-8200L, 2.0L) == 0x9p-16400L);
	static_assert(ccm::powl(-0x3p-5464L, 3.0L) == -0x1bp-16392L);
	static_assert(ccm::powl(0x9p-10928L, 1.5L) == 0x1bp-16392L);
	static_assert(ccm::powl(0x1p-16384L, 0x1.fff8p-1L) == 0x1p-16383L);
#endif
	static_assert(ccm::pow(-0.0, -std::numeric_limits<double>::infinity()) == std::numeric_limits<double>::infinity());
	static_assert(ccm::powf(0.0F, -std::numeric_limits<float>::infinity()) == std::numeric_limits<float>::infinity());
#ifdef CCMATH_HAS_PERMISSIVE_ERRNO_CONSTANTS
	static_assert(ccm::pow(0.0, -3.0) == std::numeric_limits<double>::infinity());
	constexpr auto mode = ccm::_internal::support::fenv::constant_eval_rounding_mode();
	static_assert(ccm::pow(0x1.0000000000001p-716, 1.5) == (mode == CCM_FE_UPWARD ? 0x1p-1073 : 0x1p-1074));
#endif
}

TEST(CcmathConstexprErrno, RuntimeStillUsesTheConfiguredErrnoMode)
{
	using namespace ccm::_internal::support::fenv;
	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());
	volatile double zero  = 0.0;
	const int saved_errno = errno;
	errno				  = EDOM;
	const double result	  = ccm::log(zero);
	const int observed	  = errno;
	errno				  = saved_errno;
	EXPECT_EQ(result, -std::numeric_limits<double>::infinity());
	EXPECT_EQ(observed, (ccm_math_err_handling() & get_mode(ccm_math_err_mode::eErrno)) != 0 ? ERANGE : EDOM);
}

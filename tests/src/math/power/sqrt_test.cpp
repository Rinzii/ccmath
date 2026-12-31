/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

// Workaround for the GitHub Actions causing SEH exceptions
// https://github.com/actions/runner-images/issues/10004#
// NOLINTNEXTLINE

#include "ccmath/__internal/types/int128_types.hpp"
#include "ccmath/ccmath.hpp"
#include "utils/fenv_fixture.hpp"
#include "utils/fp_matcher.hpp"

#include <gtest/gtest.h>

#include <cerrno>
#include <cmath>
#include <cstdint>
#include <limits>

TEST(CcmathPowerTests, SqrtEvaluatesInConstantExpressions)
{
	static_assert(ccm::sqrt(0.0) == 0.0);
	static_assert(ccm::sqrt(2.25) == 1.5);

	static_assert(ccm::sqrtf(0x1.000002p0F) == 1.0F);
	static_assert(ccm::sqrtf(0x1.000004p0F) == 0x1.000002p0F);
	static_assert(ccm::sqrt(0x1.0000000000001p0) == 1.0);
	static_assert(ccm::sqrt(0x1.0000000000002p0) == 0x1.0000000000001p0);
	static_assert(ccm::sqrt(0x1.0000008000001p0) == 0x1.0000004p0);

	static_assert(ccm::sqrtf(0x1.600462p0F) == 0x1.2c31a4p0F);
	static_assert(ccm::sqrt(0x1.600002p0) == 0x1.2c2fc66f96b4p0);

	static_assert(ccm::sqrtf(0x1p-149F) == 0x1.6a09e6p-75F);
	static_assert(ccm::sqrt(0x1p-1073) == 0x1.6a09e667f3bcdp-537);

	constexpr double sqrt_two = ccm::sqrt(2.0);
	EXPECT_DOUBLE_EQ(sqrt_two, std::sqrt(2.0));
}

TEST(CcmathPowerTests, SqrtPreservesSignedZero)
{
	ccm::test::ExpectFpEq(ccm::sqrt(0.0), 0.0);
	ccm::test::ExpectFpEq(ccm::sqrt(-0.0), -0.0);
}

TEST(CcmathPowerTests, SqrtRuntimeRounding)
{
	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());

	for (const int mode : ccm::test::kCcmathRoundingModes)
	{
		const ccm::test::ScopedRoundingMode rounding(mode);
		ASSERT_TRUE(rounding.active());
		volatile float x  = 2.0F;
		volatile double y = 2.0;
		EXPECT_EQ(ccm::sqrtf(x), mode == FE_UPWARD ? 0x1.6a09e8p0F : 0x1.6a09e6p0F);
		EXPECT_EQ(ccm::sqrt(y), mode == FE_UPWARD || mode == FE_TONEAREST ? 0x1.6a09e667f3bcdp0 : 0x1.6a09e667f3bccp0);
	}
}

template <int FractionBits>
void CheckSqrtSeedBoundaries()
{
	using ccm::_internal::gen::internal::impl::normalized_sqrt;
	using ccm::_internal::types::uint128_t;

	constexpr std::uint64_t one = std::uint64_t{1} << FractionBits;
	constexpr auto step			= one >> 16;

	for (auto start = one; start < 4 * one; start += step)
	{
		for (const auto mantissa : {start, start + step - 1})
		{
			const auto radicand = static_cast<uint128_t>(mantissa) << FractionBits;
			const auto root		= static_cast<uint128_t>(normalized_sqrt<FractionBits>(mantissa));
			ASSERT_LE(root * root, radicand);
			ASSERT_GT((root + 1) * (root + 1), radicand);
		}
	}
}

TEST(CcmathPowerTests, SqrtGenericSeedBoundaries)
{
	CheckSqrtSeedBoundaries<23>();
	CheckSqrtSeedBoundaries<52>();
}

TEST(CcmathPowerTests, SqrtGenericRoundingAtSquareBoundaries)
{
	using ccm::_internal::gen::sqrt_gen;
	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());

	for (const int mode : ccm::test::kCcmathRoundingModes)
	{
		const ccm::test::ScopedRoundingMode rounding(mode);
		ASSERT_TRUE(rounding.active());
		const bool round_up = mode == FE_UPWARD || mode == FE_TONEAREST;

		volatile float below_square			= 0x1.000004p0F;
		volatile double below_square_double = 0x1.0000008p0;
		EXPECT_EQ(sqrt_gen(below_square), round_up ? 0x1.000002p0F : 1.0F);
		EXPECT_EQ(sqrt_gen(below_square_double), round_up ? 0x1.0000004p0 : 0x1.0000003ffffffp0);

		volatile double square		 = 0x1.0000008000001p0;
		volatile double above_square = 0x1.0000008000002p0;
		EXPECT_EQ(sqrt_gen(square), 0x1.0000004p0);
		EXPECT_EQ(sqrt_gen(above_square), mode == FE_UPWARD ? 0x1.0000004000001p0 : 0x1.0000004p0);

		volatile float below_four		  = 0x1.fffffep1F;
		volatile double below_four_double = 0x1.fffffffffffffp1;
		EXPECT_EQ(sqrt_gen(below_four), mode == FE_UPWARD ? 2.0F : 0x1.fffffep0F);
		EXPECT_EQ(sqrt_gen(below_four_double), mode == FE_UPWARD ? 2.0 : 0x1.fffffffffffffp0);
	}
}

TEST(CcmathPowerTests, SqrtRuntimeSubnormals)
{
	volatile float x  = 0x1p-148F;
	volatile double y = 0x1p-1074;
	EXPECT_EQ(ccm::sqrtf(x), 0x1p-74F);
	EXPECT_EQ(ccm::sqrt(y), 0x1p-537);
	EXPECT_EQ(ccm::_internal::gen::sqrt_gen(x), 0x1p-74F);
	EXPECT_EQ(ccm::_internal::gen::sqrt_gen(y), 0x1p-537);
}

template <typename T>
void CheckSqrtDomain()
{
	using Limits = std::numeric_limits<T>;
	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());
	const int saved_errno = errno;

	for (volatile T x : {-T{0}, Limits::infinity(), -Limits::quiet_NaN(), -T{1}, -Limits::infinity()})
	{
		const bool invalid = x == -T{1} || x == -Limits::infinity();
		ASSERT_TRUE(ccm::test::ClearFenvExceptions());
		errno			= 0;
		volatile T root = ccm::sqrt(x);
		const int error = errno;
		const int flags = ccm::test::CurrentFenvExceptions();
		ccm::test::ExpectFpEq<T>(root, invalid ? Limits::quiet_NaN() : x);
		if constexpr (ccm::_internal::rt::has_native_sqrt<T>)
		{
			using namespace ccm::_internal::support::fenv;
			constexpr bool reports_errno = (ccm_math_err_handling() & get_mode(ccm_math_err_mode::eErrno)) != 0;
			EXPECT_EQ(error, invalid && reports_errno ? EDOM : 0);
			EXPECT_EQ(flags & FE_INVALID, invalid && ccm::test::ReportsFenvExceptions() ? FE_INVALID : 0);
		}
	}

	errno = saved_errno;
}

TEST(CcmathPowerTests, SqrtRuntimeDomain)
{
	CheckSqrtDomain<float>();
	CheckSqrtDomain<double>();
}

TEST(CcmathPowerTests, SqrtMatchesStdForPositiveDoubles)
{
	EXPECT_EQ(ccm::sqrt(1.0), std::sqrt(1.0));
	EXPECT_EQ(ccm::sqrt(2.0), std::sqrt(2.0));
	EXPECT_EQ(ccm::sqrt(4.0), std::sqrt(4.0));
	EXPECT_EQ(ccm::sqrt(8.0), std::sqrt(8.0));
	EXPECT_EQ(ccm::sqrt(16.0), std::sqrt(16.0));
	EXPECT_EQ(ccm::sqrt(32.0), std::sqrt(32.0));
	EXPECT_EQ(ccm::sqrt(64.0), std::sqrt(64.0));
	EXPECT_EQ(ccm::sqrt(128.0), std::sqrt(128.0));
	EXPECT_EQ(ccm::sqrt(256.0), std::sqrt(256.0));

	// Test decimal values
	EXPECT_EQ(ccm::sqrt(0.1), std::sqrt(0.1));
	EXPECT_EQ(ccm::sqrt(0.2), std::sqrt(0.2));
	EXPECT_EQ(ccm::sqrt(0.3), std::sqrt(0.3));
	EXPECT_EQ(ccm::sqrt(0.4), std::sqrt(0.4));
	EXPECT_EQ(ccm::sqrt(0.5), std::sqrt(0.5));
}

TEST(CcmathPowerTests, Sqrt_Double_EdgeCases)
{
	// Test edge cases
	EXPECT_EQ(ccm::sqrt(std::numeric_limits<double>::min()), std::sqrt(std::numeric_limits<double>::min()));
	EXPECT_EQ(ccm::sqrt(std::numeric_limits<double>::max()), std::sqrt(std::numeric_limits<double>::max()));

	// EXPECT_EQ(ccm::sqrt(std::numeric_limits<double>::lowest()), std::sqrt(std::numeric_limits<double>::lowest()));
}

/*
TEST(CcmathPowerTests, Sqrt_LDouble)
{
	// Test values that are 2^x
	EXPECT_EQ(ccm::sqrt(0.0L), std::sqrt(0.0L));
	EXPECT_EQ(ccm::sqrt(1.0L), std::sqrt(1.0L));
	EXPECT_EQ(ccm::sqrt(2.0L), std::sqrt(2.0L));
	EXPECT_EQ(ccm::sqrt(4.0L), std::sqrt(4.0L));
	EXPECT_EQ(ccm::sqrt(8.0L), std::sqrt(8.0L));
	EXPECT_EQ(ccm::sqrt(16.0L), std::sqrt(16.0L));
	EXPECT_EQ(ccm::sqrt(32.0L), std::sqrt(32.0L));
	EXPECT_EQ(ccm::sqrt(64.0L), std::sqrt(64.0L));
	EXPECT_EQ(ccm::sqrt(128.0L), std::sqrt(128.0L));
	EXPECT_EQ(ccm::sqrt(256.0L), std::sqrt(256.0L));

	// Test decimal values
	EXPECT_EQ(ccm::sqrt(0.1L), std::sqrt(0.1L));
	EXPECT_EQ(ccm::sqrt(0.2L), std::sqrt(0.2L));
	EXPECT_EQ(ccm::sqrt(0.3L), std::sqrt(0.3L));
	EXPECT_EQ(ccm::sqrt(0.4L), std::sqrt(0.4L));
	EXPECT_EQ(ccm::sqrt(0.5L), std::sqrt(0.5L));
}

TEST(CcmathPowerTests, Sqrt_LDouble_EdgeCases)
{
	// Test edge cases
	EXPECT_EQ(ccm::sqrt(std::numeric_limits<long double>::min()), std::sqrt(std::numeric_limits<long double>::min()));
	EXPECT_EQ(ccm::sqrt(std::numeric_limits<long double>::max()), std::sqrt(std::numeric_limits<long double>::max()));
}

#if !(defined(__GNUC__) && (__GNUC__ > 6 || (__GNUC__ == 6 && __GNUC_MINOR__ >= 1)) && !defined(__clang__))

TEST(CcmathPowerTests, Sqrt_RT_Float)
{
	// Test values that are 2^x

	using namespace ccm::rt;

	EXPECT_EQ(sqrt_rt(0.0F), std::sqrt(0.0F));
	EXPECT_EQ(sqrt_rt(1.0F), std::sqrt(1.0F));
	EXPECT_EQ(sqrt_rt(2.0F), std::sqrt(2.0F));
	EXPECT_EQ(sqrt_rt(4.0F), std::sqrt(4.0F));
	EXPECT_EQ(sqrt_rt(8.0F), std::sqrt(8.0F));
	EXPECT_EQ(sqrt_rt(16.0F), std::sqrt(16.0F));
	EXPECT_EQ(sqrt_rt(32.0F), std::sqrt(32.0F));
	EXPECT_EQ(sqrt_rt(64.0F), std::sqrt(64.0F));
	EXPECT_EQ(sqrt_rt(128.0F), std::sqrt(128.0F));
	EXPECT_EQ(sqrt_rt(256.0F), std::sqrt(256.0F));

	// Test decimal values
	EXPECT_EQ(sqrt_rt(0.1F), std::sqrt(0.1F));
	EXPECT_EQ(sqrt_rt(0.2F), std::sqrt(0.2F));
	EXPECT_EQ(sqrt_rt(0.3F), std::sqrt(0.3F));
	EXPECT_EQ(sqrt_rt(0.4F), std::sqrt(0.4F));
	EXPECT_EQ(sqrt_rt(0.5F), std::sqrt(0.5F));
}

TEST(CcmathPowerTests, Sqrt_RT_Float_EdgeCases)
{
	using namespace ccm::rt;

	// Test edge cases
	EXPECT_EQ(sqrt_rt(std::numeric_limits<float>::min()), std::sqrt(std::numeric_limits<float>::min()));
	EXPECT_EQ(sqrt_rt(std::numeric_limits<float>::max()), std::sqrt(std::numeric_limits<float>::max()));


	//EXPECT_EQ(ccm::sqrt(std::numeric_limits<double>::lowest()), std::sqrt(std::numeric_limits<double>::lowest()));
}

TEST(CcmathPowerTests, Sqrt_RT_Double)
{
	// Test values that are 2^x

	using namespace ccm::rt;

	EXPECT_EQ(sqrt_rt(0.0), std::sqrt(0.0));
	EXPECT_EQ(sqrt_rt(1.0), std::sqrt(1.0));
	EXPECT_EQ(sqrt_rt(2.0), std::sqrt(2.0));
	EXPECT_EQ(sqrt_rt(4.0), std::sqrt(4.0));
	EXPECT_EQ(sqrt_rt(8.0), std::sqrt(8.0));
	EXPECT_EQ(sqrt_rt(16.0), std::sqrt(16.0));
	EXPECT_EQ(sqrt_rt(32.0), std::sqrt(32.0));
	EXPECT_EQ(sqrt_rt(64.0), std::sqrt(64.0));
	EXPECT_EQ(sqrt_rt(128.0), std::sqrt(128.0));
	EXPECT_EQ(sqrt_rt(256.0), std::sqrt(256.0));

	// Test decimal values
	EXPECT_EQ(sqrt_rt(0.1), std::sqrt(0.1));
	EXPECT_EQ(sqrt_rt(0.2), std::sqrt(0.2));
	EXPECT_EQ(sqrt_rt(0.3), std::sqrt(0.3));
	EXPECT_EQ(sqrt_rt(0.4), std::sqrt(0.4));
	EXPECT_EQ(sqrt_rt(0.5), std::sqrt(0.5));
}

TEST(CcmathPowerTests, Sqrt_RT_Double_EdgeCases)
{
	using namespace ccm::rt;

	// Test edge cases
	EXPECT_EQ(sqrt_rt(std::numeric_limits<double>::min()), std::sqrt(std::numeric_limits<double>::min()));
	EXPECT_EQ(sqrt_rt(std::numeric_limits<double>::max()), std::sqrt(std::numeric_limits<double>::max()));


	//EXPECT_EQ(ccm::sqrt(std::numeric_limits<double>::lowest()), std::sqrt(std::numeric_limits<double>::lowest()));
}

// LDouble test cases are to ensure LDouble still works during runtime.
// If LDouble is not the same as double Simd will not be used and will instead use the generic runtime version.

TEST(CcmathPowerTests, Sqrt_RT_LDouble)
{
	// Test values that are 2^x

	using namespace ccm::rt;

	EXPECT_EQ(sqrt_rt(0.0L), std::sqrt(0.0L));
	EXPECT_EQ(sqrt_rt(1.0L), std::sqrt(1.0L));
	EXPECT_EQ(sqrt_rt(2.0L), std::sqrt(2.0L));
	EXPECT_EQ(sqrt_rt(4.0L), std::sqrt(4.0L));
	EXPECT_EQ(sqrt_rt(8.0L), std::sqrt(8.0L));
	EXPECT_EQ(sqrt_rt(16.0L), std::sqrt(16.0L));
	EXPECT_EQ(sqrt_rt(32.0L), std::sqrt(32.0L));
	EXPECT_EQ(sqrt_rt(64.0L), std::sqrt(64.0L));
	EXPECT_EQ(sqrt_rt(128.0L), std::sqrt(128.0L));
	EXPECT_EQ(sqrt_rt(256.0L), std::sqrt(256.0L));

	// Test decimal values
	EXPECT_EQ(sqrt_rt(0.1L), std::sqrt(0.1L));
	EXPECT_EQ(sqrt_rt(0.2L), std::sqrt(0.2L));
	EXPECT_EQ(sqrt_rt(0.3L), std::sqrt(0.3L));
	EXPECT_EQ(sqrt_rt(0.4L), std::sqrt(0.4L));
	EXPECT_EQ(sqrt_rt(0.5L), std::sqrt(0.5L));
}

TEST(CcmathPowerTests, Sqrt_RT_LDouble_EdgeCases)
{
	using namespace ccm::rt;

	// Test edge cases
	EXPECT_EQ(sqrt_rt(std::numeric_limits<long double>::min()), std::sqrt(std::numeric_limits<long double>::min()));
	EXPECT_EQ(sqrt_rt(std::numeric_limits<long double>::max()), std::sqrt(std::numeric_limits<long double>::max()));


	//EXPECT_EQ(ccm::sqrt(std::numeric_limits<double>::lowest()), std::sqrt(std::numeric_limits<double>::lowest()));
}
#endif // defined(__GNUC__) && (__GNUC__ > 6 || (__GNUC__ == 6 && __GNUC_MINOR__ >= 1)) && !defined(__clang__)
*/

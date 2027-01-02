/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "ccmath/__internal/support/fp/fp_bits.hpp"
#include "ccmath/__internal/types/double_double.hpp"
#include "utils/fenv_fixture.hpp"

#include <gtest/gtest.h>

#include <cfenv>
#include <cstddef>
#include <cstdint> // IWYU pragma: keep
#include <limits>

namespace
{
	namespace types = ccm::_internal::types;
	using FPBits_t	= ccm::_internal::support::fp::FPBits<double>;

	// Expected bits come from mpfr_fma at 53 bits with mpfr_subnormalize (https://doi.org/10.1145/1236463.1236468).
	struct FmaCase
	{
		std::uint64_t x, y, z, expected;
	};

	constexpr FmaCase kShortcutCases[] = {
		// The product is halfway between 1 and its predecessor (section IV-A of Boldo and Melquiond: https://doi.org/10.1109/TC.2007.70819).
		{0x3ff0000002000000ULL, 0x3feffffffc000000ULL, 0x3690000000000000ULL, 0x3ff0000000000000ULL},
		{0x3ff0000002000000ULL, 0x3feffffffc000000ULL, 0xb690000000000000ULL, 0x3fefffffffffffffULL},
		{0x3ff0000002000000ULL, 0x3feffffffc000000ULL, 0x0000000000000000ULL, 0x3ff0000000000000ULL},
		{0xbff0000002000000ULL, 0x3feffffffc000000ULL, 0x3690000000000000ULL, 0xbfefffffffffffffULL},
		{0xbff0000002000000ULL, 0x3feffffffc000000ULL, 0xb690000000000000ULL, 0xbff0000000000000ULL},
		// Midpoint with an addend 746 binades below
		{0x3ff0000002000000ULL, 0x3feffffffc000000ULL, 0x0df0000000000000ULL, 0x3ff0000000000000ULL},
		// Halfway sums with exact products.
		{0x3ff0000000000000ULL, 0x3ff0000000000000ULL, 0x3ca0000000000000ULL, 0x3ff0000000000000ULL},
		{0x3ff0000000000001ULL, 0x3ff0000000000000ULL, 0x3ca0000000000000ULL, 0x3ff0000000000002ULL},
		// Inexact product pushes the sum above the tie
		{0x3ff0000000000001ULL, 0x3ff0000000000001ULL, 0x3ca0000000000000ULL, 0x3ff0000000000003ULL},
		{0x3ff0000000000001ULL, 0x3ff0000000000001ULL, 0xbca0000000000000ULL, 0x3ff0000000000002ULL},
		// Cancellation leaves only the product error.
		{0x3ff0000000000001ULL, 0x3ff0000000000001ULL, 0xbff0000000000002ULL, 0x3970000000000000ULL},
		{0x40223456789abcdeULL, 0xbf8fedcba9876543ULL, 0x3d71111111111111ULL, 0xbfc229fb41b894a0ULL},
		{0x3f3b8cee62b1f0a3ULL, 0x4086a09e667f3bcdULL, 0xbfc921fb54442d18ULL, 0x3fbba8bd06f60a3bULL},
		{0x3fffffffffffffffULL, 0x3fffffffffffffffULL, 0x3cbfffffffffffffULL, 0x400fffffffffffffULL},
		// Product 800 binades below the addend
		{0x26f0000000000000ULL, 0x26f0000000000000ULL, 0x3ff0000000000000ULL, 0x3ff0000000000000ULL},
		{0xa3d0000000000000ULL, 0x23d0000000000000ULL, 0x3ff0000000000000ULL, 0x3ff0000000000000ULL},
		{0x23d0000000000000ULL, 0x23d0000000000000ULL, 0x3fefffffffffffffULL, 0x3fefffffffffffffULL},
		// At the limits of the constexpr shortcut.
		{0x7dd8000000000000ULL, 0x3fe4000000000000ULL, 0x7ddc000000000000ULL, 0x7de5800000000000ULL},
		{0x021f000000000000ULL, 0x459f000000000000ULL, 0x07bf000000000000ULL, 0x07d6c40000000000ULL},
		{0x3ff0000001000000ULL, 0x3ff0000001000000ULL, 0x07b0000000000000ULL, 0x3ff0000002000000ULL},
		// Signed zeros in the product and the addend.
		{0x0000000000000000ULL, 0x4014000000000000ULL, 0x8000000000000000ULL, 0x0000000000000000ULL},
		{0x8000000000000000ULL, 0x4014000000000000ULL, 0x8000000000000000ULL, 0x8000000000000000ULL},
		{0x8000000000000000ULL, 0xc014000000000000ULL, 0x8000000000000000ULL, 0x0000000000000000ULL},
		{0x8000000000000000ULL, 0x4014000000000000ULL, 0x4008000000000000ULL, 0x4008000000000000ULL},
		// Zero product with a subnormal factor and a subnormal addend
		{0x0000000000000018ULL, 0x0000000000000000ULL, 0x8000000000000001ULL, 0x8000000000000001ULL},
		{0x4098000000000000ULL, 0x3fc4000000000000ULL, 0x0000000000000000ULL, 0x406e000000000000ULL},
		{0x3ff0000000000001ULL, 0x3ff0000000000001ULL, 0x8000000000000000ULL, 0x3ff0000000000002ULL},
	};
	constexpr FmaCase kFallbackCases[] = {
		// Exact cancellation to zero
		{0x4008000000000000ULL, 0x4014000000000000ULL, 0xc02e000000000000ULL, 0x0000000000000000ULL},
		{0xc008000000000000ULL, 0x4014000000000000ULL, 0x402e000000000000ULL, 0x0000000000000000ULL},
		// Product far below the range
		{0x1a70000000000000ULL, 0x1a70000000000000ULL, 0x0000000000000001ULL, 0x0000000000000001ULL},
		// The product underflows to -0 with a zero addend.
		{0x1a70000000000000ULL, 0x9a70000000000000ULL, 0x0000000000000000ULL, 0x8000000000000000ULL},
		// Outside the constexpr exponent limits.
		{0x0178000000000000ULL, 0x7838000000000000ULL, 0x3ff0000000000000ULL, 0x3ff0000000000000ULL},
		{0x0000000000000001ULL, 0x4330000000000000ULL, 0x0000000000004000ULL, 0x0010000000004000ULL},
		{0x7de8000000000000ULL, 0x3fe0000000000000ULL, 0x3ff0000000000000ULL, 0x7dd8000000000000ULL},
		{0x6570000000000000ULL, 0x58f0000000000000ULL, 0xfe70000000000000ULL, 0x0000000000000000ULL},
		{0x3ff0000001000000ULL, 0x3ff0000001000000ULL, 0x07a0000000000000ULL, 0x3ff0000002000000ULL},
		// Sum close to the overflow threshold
		{0x5f30000000000000ULL, 0x5f30000000000000ULL, 0x7e78000000000000ULL, 0x7e84000000000000ULL},
	};

	constexpr double from_bits(std::uint64_t bits)
	{
		return FPBits_t(bits).get_val();
	}

	constexpr std::uint64_t to_bits(double value)
	{
		return FPBits_t(value).uintval();
	}

	template <std::size_t N>
	constexpr int first_exact_fma_mismatch(const FmaCase (&cases)[N])
	{
		for (std::size_t i = 0; i < N; ++i)
		{
			const double got = types::exact_fma(from_bits(cases[i].x), from_bits(cases[i].y), from_bits(cases[i].z));
			if (to_bits(got) != cases[i].expected)
			{
				return static_cast<int>(i);
			}
		}

		return -1;
	}

	template <std::size_t N>
	constexpr int first_shortcut_mismatch(const FmaCase (&cases)[N], bool applies)
	{
		for (std::size_t i = 0; i < N; ++i)
		{
			double got		   = 0.0;
			const bool applied = types::exact_fma_ct_nearest(from_bits(cases[i].x), from_bits(cases[i].y), from_bits(cases[i].z), got);
			if (applied != applies || (applied && to_bits(got) != cases[i].expected))
			{
				return static_cast<int>(i);
			}
		}

		return -1;
	}

	constexpr bool same_bits(double a, double b)
	{
		return to_bits(a) == to_bits(b);
	}
} // namespace

TEST(CcmathInternalTypesTests, ExactFmaConstantEvaluationMatchesMpfr)
{
	constexpr int shortcut = first_exact_fma_mismatch(kShortcutCases);
	constexpr int fallback = first_exact_fma_mismatch(kFallbackCases);
	EXPECT_EQ(shortcut, -1) << "kShortcutCases index";
	EXPECT_EQ(fallback, -1) << "kFallbackCases index";
}

TEST(CcmathInternalTypesTests, ExactFmaSoftwareShortcutMatchesMpfr)
{
	// Keep these calls constexpr so the compiler cannot contract the split into an FMA.
	constexpr int applied  = first_shortcut_mismatch(kShortcutCases, true);
	constexpr int declined = first_shortcut_mismatch(kFallbackCases, false);
	EXPECT_EQ(applied, -1) << "kShortcutCases index";
	EXPECT_EQ(declined, -1) << "kFallbackCases index";
}

TEST(CcmathInternalTypesTests, ExactFmaRunTimeMatchesMpfr)
{
	const auto check = [](const FmaCase & c)
	{
		volatile double x = from_bits(c.x);
		volatile double y = from_bits(c.y);
		volatile double z = from_bits(c.z);
		const double got  = types::exact_fma(x, y, z);
		EXPECT_EQ(to_bits(got), c.expected) << "x=0x" << std::hex << c.x << " y=0x" << c.y << " z=0x" << c.z;
	};

	for (const auto & c : kShortcutCases)
	{
		check(c);
	}

	for (const auto & c : kFallbackCases)
	{
		check(c);
	}
}

#ifdef CCMATH_RUNTIME_FMA
TEST(CcmathInternalTypesTests, ExactFmaPreservesInexactFlag)
{
	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());
	volatile double one		 = 1.0;
	volatile double half_ulp = 0x1p-53;

	for (const int mode : ccm::test::kCcmathRoundingModes)
	{
		const ccm::test::ScopedRoundingMode rounding(mode);
		ASSERT_TRUE(rounding.active());

		for (int preset : {0, FE_INEXACT})
		{
			ASSERT_TRUE(ccm::test::ClearFenvExceptions());
			if (preset != 0)
			{
				ASSERT_EQ(std::feraiseexcept(preset), 0);
			}

			const double result = types::exact_fma(one, one, half_ulp);
			EXPECT_EQ(ccm::test::CurrentFenvExceptions(), preset);
			EXPECT_EQ(result, mode == FE_UPWARD ? 0x1.0000000000001p0 : 1.0);
		}
	}
}
#endif

TEST(CcmathInternalTypesTests, ExactFmaShortcutRange)
{
	constexpr double nan = std::numeric_limits<double>::quiet_NaN();
	constexpr double inf = std::numeric_limits<double>::infinity();

	static_assert(types::exact_fma_ct_in_range(0x1.0p-990, 0x1.0p+90, 0x1.0p-900));
	static_assert(types::exact_fma_ct_in_range(-0x1.fp+990, 0x1.fp+0, -0x1.fp+990));
	static_assert(!types::exact_fma_ct_in_range(0x1.fp-991, 0x1.0p+200, 1.0));
	static_assert(!types::exact_fma_ct_in_range(0x1.0p+991, 0x1.0p-200, 1.0));
	static_assert(!types::exact_fma_ct_in_range(0x1.0p-451, 0x1.0p-450, 1.0));
	static_assert(!types::exact_fma_ct_in_range(0x1.0p+496, 0x1.0p+495, 1.0));
	static_assert(!types::exact_fma_ct_in_range(1.0, 1.0, 0x1.fp-901));
	static_assert(!types::exact_fma_ct_in_range(1.0, 1.0, 0x1.0p+991));
	static_assert(!types::exact_fma_ct_in_range(0.0, 1.0, 1.0));
	static_assert(!types::exact_fma_ct_in_range(1.0, 1.0, 0.0));
	static_assert(!types::exact_fma_ct_in_range(0x1.0p-1074, 0x1.0p+600, 1.0));
	static_assert(!types::exact_fma_ct_in_range(inf, 1.0, 1.0));
	static_assert(!types::exact_fma_ct_in_range(1.0, nan, 1.0));
	static_assert(!types::exact_fma_ct_in_range(1.0, 1.0, inf));

	constexpr bool declines_non_finite = []() constexpr
	{
		double result = 0.0;
		return !types::exact_fma_ct_nearest(0.0, std::numeric_limits<double>::infinity(), 1.0, result) &&
			   !types::exact_fma_ct_nearest(0.0, 1.0, std::numeric_limits<double>::quiet_NaN(), result) &&
			   !types::exact_fma_ct_nearest(std::numeric_limits<double>::infinity(), 1.0, 0.0, result);
	}();
	EXPECT_TRUE(declines_non_finite);
}

TEST(CcmathInternalTypesTests, ExactFmaRouteSelection)
{
	using Route			 = types::ExactFmaCtRoute;
	constexpr double nan = std::numeric_limits<double>::quiet_NaN();
	constexpr double inf = std::numeric_limits<double>::infinity();

	static_assert(types::exact_fma_ct_exponent(1.0) == 0);
	static_assert(types::exact_fma_ct_exponent(-0x1.fffffffffffffp+990) == 990);
	static_assert(types::exact_fma_ct_exponent(0x1.0p-1022) == -1022);
	static_assert(types::exact_fma_ct_exponent(0x1.0p-1074) == -1023);
	static_assert(types::exact_fma_ct_exponent(-0.0) == -1023);
	static_assert(types::exact_fma_ct_exponent(-inf) == 1024);
	static_assert(types::exact_fma_ct_exponent(nan) == 1024);

	static_assert(types::exact_fma_ct_route(0.0, 5.0, 3.0) == Route::zero_product);
	static_assert(types::exact_fma_ct_route(5.0, -0.0, 0x1.0p-1074) == Route::zero_product);
	static_assert(types::exact_fma_ct_route(0x1.0p-1074, 0.0, -0.0) == Route::zero_product);
	static_assert(types::exact_fma_ct_route(0.0, inf, 1.0) == Route::software);
	static_assert(types::exact_fma_ct_route(0.0, 1.0, nan) == Route::software);
	static_assert(types::exact_fma_ct_route(0.0, 1.0, inf) == Route::software);

	static_assert(types::exact_fma_ct_route(3.0, 5.0, 0.0) == Route::zero_addend);
	static_assert(types::exact_fma_ct_route(3.0, 5.0, -0.0) == Route::zero_addend);
	static_assert(types::exact_fma_ct_route(0x1.0p-600, 0x1.0p-600, 0.0) == Route::software);
	static_assert(types::exact_fma_ct_route(inf, 1.0, 0.0) == Route::software);

	static_assert(types::exact_fma_ct_route(3.0, 5.0, 1.0) == Route::in_range);
	static_assert(types::exact_fma_ct_route(0x1.0p-990, 0x1.0p+90, -0x1.0p-900) == Route::in_range);
	static_assert(types::exact_fma_ct_route(3.0, 5.0, 0x1.fp-901) == Route::software);
	static_assert(types::exact_fma_ct_route(3.0, 5.0, 0x1.0p-1074) == Route::software);
	static_assert(types::exact_fma_ct_route(0x1.0p-1074, 0x1.0p+600, 1.0) == Route::software);
	static_assert(types::exact_fma_ct_route(nan, 1.0, 1.0) == Route::software);
	static_assert(types::exact_fma_ct_route(1.0, 1.0, nan) == Route::software);
	SUCCEED();
}

TEST(CcmathInternalTypesTests, ExactFmaSingleResidual)
{
	constexpr double x = 1.0 + 0x1p-27;
	constexpr double y = 1.0 - 0x1p-27;
	static_assert(same_bits(types::fma_round_to_odd(0.5, 2.0, 0x1p-53), 1.0));
	static_assert(same_bits(types::fma_round_to_odd(x, y, -1.0), -0x1p-54));
	static_assert(same_bits(types::fma_round_to_odd(x, y, 0x1p-53), 1.0));
	SUCCEED();
}

TEST(CcmathInternalTypesTests, AddRoundToOdd)
{
	constexpr double above_one = 1.0 + 0x1.0p-52;
	constexpr double below_one = 1.0 - 0x1.0p-53;

	static_assert(same_bits(types::add_round_to_odd(1.0, 0x1.0p-60), above_one));
	static_assert(same_bits(types::add_round_to_odd(1.0, -0x1.0p-60), below_one));
	static_assert(same_bits(types::add_round_to_odd(-1.0, 0x1.0p-60), -below_one));
	static_assert(same_bits(types::add_round_to_odd(-1.0, -0x1.0p-60), -above_one));
	static_assert(same_bits(types::add_round_to_odd(0x1.0p-60, 1.0), above_one));

	static_assert(same_bits(types::add_round_to_odd(1.0, 0x1.0p-53), above_one));
	static_assert(same_bits(types::add_round_to_odd(1.0 + 0x1.0p-51, -0x1.0p-53), above_one));
	static_assert(same_bits(types::add_round_to_odd(above_one, 0x1.0p-60), above_one));

	static_assert(same_bits(types::add_round_to_odd(1.0, 1.0), 2.0));
	static_assert(same_bits(types::add_round_to_odd(1.0, 0x1.0p-52), above_one));
	static_assert(same_bits(types::add_round_to_odd(1.0, -1.0), 0.0));
	SUCCEED();
}

TEST(CcmathInternalTypesTests, TwoSumAndDekkerProductAreErrorFree)
{
	constexpr types::DoubleDouble sum = types::two_sum(1.0, 0x1.0p-60);
	static_assert(same_bits(sum.hi, 1.0) && same_bits(sum.lo, 0x1.0p-60));

	constexpr types::DoubleDouble swapped = types::two_sum(0x1.0p-60, 1.0);
	static_assert(same_bits(swapped.hi, 1.0) && same_bits(swapped.lo, 0x1.0p-60));

	constexpr types::DoubleDouble exact = types::two_sum(1.0 + 0x1.0p-52, 1.0 + 0x1.0p-52);
	static_assert(same_bits(exact.hi, 2.0 + 0x1.0p-51) && exact.lo == 0.0);
	constexpr types::DoubleDouble tie = types::two_sum(1.0 + 0x1.0p-52, 0x1.0p-53);
	static_assert(same_bits(tie.hi, 1.0 + 0x1.0p-51) && same_bits(tie.lo, -0x1.0p-53));

	constexpr types::DoubleDouble midpoint = types::dekker_mult(1.0 + 0x1.0p-27, 1.0 - 0x1.0p-27);
	static_assert(same_bits(midpoint.hi, 1.0) && same_bits(midpoint.lo, -0x1.0p-54));
	constexpr types::DoubleDouble square = types::dekker_mult(1.0 + 0x1.0p-52, 1.0 + 0x1.0p-52);
	static_assert(same_bits(square.hi, 1.0 + 0x1.0p-51) && same_bits(square.lo, 0x1.0p-104));
	SUCCEED();
}

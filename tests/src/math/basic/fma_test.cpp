/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "utils/fenv_fixture.hpp"
#include "utils/fp_matcher.hpp"
#include "utils/math_samples.hpp"
#include "utils/std_compare.hpp"
#include "utils/test_runtime.hpp"

#include <gtest/gtest.h>

#include <ccmath/__internal/support/bit_cast.hpp>
#include <ccmath/__internal/support/fp/fma.hpp>
#include <ccmath/ccmath.hpp>

#include <cerrno>
#include <cfenv>
#include <cmath>
#include <cstdint> // IWYU pragma: keep
#include <limits>
#include <type_traits>

namespace
{
	template <typename T>
	constexpr bool same_bits(T lhs, T rhs)
	{
		if constexpr (std::is_same_v<T, float>)
		{
			return ccm::_internal::support::bit_cast<std::uint32_t>(lhs) == ccm::_internal::support::bit_cast<std::uint32_t>(rhs);
		}
		else if constexpr (std::is_same_v<T, double>)
		{
			return ccm::_internal::support::bit_cast<std::uint64_t>(lhs) == ccm::_internal::support::bit_cast<std::uint64_t>(rhs);
		}
		else
		{
			return lhs == rhs;
		}
	}

	constexpr float kFloatResidual = ccm::fmaf(0x1.fffep-1F, 0x1.fffep-1F, -(0x1.fffep-1F * 0x1.fffep-1F));
#if CCMATH_TEST_CONSTEXPR_MULTIWORD_MUL
	constexpr double kDoubleResidual = ccm::fma(0x1.ffffffffffep-1, 0x1.ffffffffffep-1, -(0x1.ffffffffffep-1 * 0x1.ffffffffffep-1));
#endif

	static_assert(std::is_same_v<decltype(ccm::fma(1, 2, 3)), double>);
	static_assert(std::is_same_v<decltype(ccm::fma(1.0F, 2, 3.0F)), double>);
	static_assert(std::is_same_v<decltype(ccm::fma(1.0F, 2, 3.0L)), long double>);

	static_assert(same_bits(kFloatResidual, 0x1p-32F), "constexpr ccm::fmaf must preserve fused residuals");
#if CCMATH_TEST_CONSTEXPR_MULTIWORD_MUL
	static_assert(ccm::fma(1, 2, 3) == 5, "ccm::fma must be usable in constant evaluation");
	static_assert(same_bits(kDoubleResidual, 0x1p-88), "constexpr ccm::fma must preserve fused residuals");
#endif

#if CCM_CONSTEXPR_ROUNDING_MODE == FE_TONEAREST
	// Double-rounding killer: (double)x*(double)y + (double)z cast back to float rounds twice and
	// returns 0x3f801000, which is 1 ulp below the correctly-rounded fused result 0x3f801001.
	// These guard the constexpr paths (which cannot use a runtime builtin) against regressing to a
	// naive double evaluation. See include/ccmath/__internal/support/fp/fma.hpp.
	inline constexpr float kKillerX				  = 0x1.001p+0F; // 1 + 2^-12
	inline constexpr float kKillerZ				  = 0x1.0p-53F;
	inline constexpr std::uint32_t kKillerCorrect = 0x3f801001U;

	static_assert(ccm::_internal::support::bit_cast<std::uint32_t>(ccm::fmaf(kKillerX, kKillerX, kKillerZ)) == kKillerCorrect,
				  "constexpr ccm::fmaf must round the fused result once, not twice");
	static_assert(ccm::_internal::support::bit_cast<std::uint32_t>(ccm::_internal::support::fp::public_fma<float>(kKillerX, kKillerX, kKillerZ)) ==
					  kKillerCorrect,
				  "constexpr public_fma<float> must round the fused result once, not twice");
	static_assert(ccm::_internal::support::bit_cast<std::uint32_t>(ccm::_internal::support::fp::generic_fma<float>(kKillerX, kKillerX, kKillerZ)) ==
					  kKillerCorrect,
				  "constexpr generic_fma<float> must round the fused result once, not twice");
	static_assert(ccm::_internal::support::bit_cast<std::uint32_t>(ccm::_internal::support::fp::fma_internal::fixed_fma<float, true>(kKillerX, kKillerX,
																																	 kKillerZ)) ==
					  kKillerCorrect,
				  "constexpr fixed_fma<float> must round the fused result once, not twice");
#endif

	using ccm::test::runtime_value;

	template <typename T>
	void CheckFmaErrors(int mode)
	{
		using Limits = std::numeric_limits<T>;
		using namespace ccm::_internal::support::fenv;
		const auto check = [](T x, T y, T z, T expected, int error)
		{
			constexpr bool reports_errno = (ccm_math_err_handling() & get_mode(ccm_math_err_mode::eErrno)) != 0;
			const int saved_errno		 = errno;
			errno						 = 0;
			volatile T fused			 = ccm::fma(runtime_value(x), runtime_value(y), runtime_value(z));
			const int observed			 = errno;
			errno						 = saved_errno;
			ccm::test::ExpectFpEq<T>(fused, expected);
			EXPECT_EQ(observed, reports_errno ? error : 0);
		};

		check(T{0}, Limits::infinity(), T{1}, Limits::quiet_NaN(), EDOM);
		check(Limits::max(), T{2}, T{0}, mode == FE_DOWNWARD || mode == FE_TOWARDZERO ? Limits::max() : Limits::infinity(), ERANGE);
		check(-Limits::max(), T{2}, T{0}, mode == FE_UPWARD || mode == FE_TOWARDZERO ? -Limits::max() : -Limits::infinity(), ERANGE);
		check(Limits::max(), T{1}, T{0}, Limits::max(), 0);
		check(Limits::denorm_min(), T{0.5}, T{0}, mode == FE_UPWARD ? Limits::denorm_min() : T{0}, ERANGE);
		check(-Limits::denorm_min(), T{0.5}, T{0}, mode == FE_DOWNWARD ? -Limits::denorm_min() : -T{0}, ERANGE);
		check(Limits::min(), T{0.5}, T{0}, Limits::min() / 2, 0);
		check(T{2}, T{3}, -T{6}, mode == FE_DOWNWARD ? -T{0} : T{0}, 0);

		const bool toward_zero = mode == FE_DOWNWARD || mode == FE_TOWARDZERO;
		check(-Limits::denorm_min(), T{0.25}, Limits::min(), toward_zero ? Limits::min() - Limits::denorm_min() : Limits::min(), toward_zero ? ERANGE : 0);
		check(-Limits::denorm_min(), Limits::denorm_min(), T{1}, toward_zero ? T{1} - Limits::epsilon() / 2 : T{1}, 0);
	}

	template <typename T>
	void CheckFmaTininess()
	{
		using Limits = std::numeric_limits<T>;
		using namespace ccm::_internal::support::fp;
		constexpr int mask = FE_UNDERFLOW | FE_INEXACT;

		for (const T x : {Limits::min(), Limits::min() + Limits::denorm_min()})
		{
			const T y = x == Limits::min() ? T{1} - Limits::epsilon() / 2 : T{1} - Limits::epsilon();
			ASSERT_TRUE(ccm::test::ClearFenvExceptions());
			volatile T product = runtime_value(x) * runtime_value(y);
			const int expected = ccm::test::CurrentFenvExceptions() & mask;
			ASSERT_NE(expected & FE_INEXACT, 0);

			for (auto fuse : {public_fma<T>, fma_internal::wide_fma<T, true>})
			{
				ASSERT_TRUE(ccm::test::ClearFenvExceptions());
				volatile T fused = fuse(runtime_value(x), runtime_value(y), T{0});
				const int flags	 = ccm::test::CurrentFenvExceptions() & mask;
				EXPECT_EQ(fused, product);
				EXPECT_EQ(flags, expected);
			}
		}
	}
} // namespace

TEST(CcmathBasicTests, FmaRuntimeErrors)
{
	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());

	for (const int mode : ccm::test::kCcmathRoundingModes)
	{
		SCOPED_TRACE(ccm::test::RoundingModeName(mode));
		const ccm::test::ScopedRoundingMode rounding(mode);
		ASSERT_TRUE(rounding.active());
		CheckFmaErrors<float>(mode);
		CheckFmaErrors<double>(mode);
		CheckFmaErrors<long double>(mode);
	}
}

#ifdef CCMATH_RUNTIME_FMA
TEST(CcmathBasicTests, FmaHardwareRangeBoundaries)
{
	using ccm::_internal::support::fp::public_fma;
	using ccm::_internal::support::fp::fma_internal::in_hardware_range;
	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());

	const auto check = [](auto low, auto high)
	{
		using T		  = decltype(low);
		const T below = std::nextafter(low, T{0});
		const T above = std::nextafter(high, std::numeric_limits<T>::infinity());
		EXPECT_FALSE(in_hardware_range(below));
		EXPECT_TRUE(in_hardware_range(-low));
		EXPECT_TRUE(in_hardware_range(high));
		EXPECT_FALSE(in_hardware_range(-above));
		EXPECT_TRUE(in_hardware_range(-T{0}));
		EXPECT_FALSE(in_hardware_range(std::numeric_limits<T>::quiet_NaN()));
		EXPECT_FALSE(in_hardware_range(std::numeric_limits<T>::infinity()));

		for (T x : {below, low, high, above})
		{
			const T y = T{1} + std::numeric_limits<T>::epsilon();

			for (T z : {-x, T{0}, T{1}})
			{
				ASSERT_TRUE(ccm::test::ClearFenvExceptions());
				const T reference = public_fma(runtime_value(x), runtime_value(y), runtime_value(z));
				const int flags	  = ccm::test::CurrentFenvExceptions();
				ASSERT_TRUE(ccm::test::ClearFenvExceptions());
				const T actual = ccm::fma(runtime_value(x), runtime_value(y), runtime_value(z));
				EXPECT_EQ(ccm::test::CurrentFenvExceptions(), flags);
				EXPECT_TRUE(same_bits(actual, reference));
			}
		}
	};

	for (const int mode : ccm::test::kCcmathRoundingModes)
	{
		SCOPED_TRACE(ccm::test::RoundingModeName(mode));
		const ccm::test::ScopedRoundingMode rounding(mode);
		ASSERT_TRUE(rounding.active());
		check(0x1p-40F, 0x1.fffffep40F);		// Float range [2^-40, 2^41).
		check(0x1p-459, 0x1.fffffffffffffp459); // Double range [2^-459, 2^460).
	}
}
#endif

TEST(CcmathBasicTests, FmaSoftwareTininessMatchesMultiplication)
{
	using namespace ccm::_internal::support::fenv;
	if constexpr ((ccm_math_err_handling() & get_mode(ccm_math_err_mode::eErrnoExcept)) != 0)
	{
		const ccm::test::ScopedFenvEnvironment environment;
		ASSERT_TRUE(environment.active());

		for (int mode : ccm::test::kCcmathRoundingModes)
		{
			SCOPED_TRACE(ccm::test::RoundingModeName(mode));
			const ccm::test::ScopedRoundingMode rounding(mode);
			ASSERT_TRUE(rounding.active());
			CheckFmaTininess<float>();
			CheckFmaTininess<double>();
		}
	}
}

#if defined(CCM_CONFIG_HAS_FENV) && !defined(CCM_MATH_HAS_ASSUME_ROUND_NEAREST_ONLY)
TEST(CcmathBasicTests, FmaObservesModeChangesForIdenticalOperands)
{
	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());
	const double x = runtime_value(1.0);
	ASSERT_TRUE(ccm::test::TrySetRoundingMode(FE_DOWNWARD));
	const double lower		= ccm::fma(x, x, 0x1p-53);
	const float lower_float = ccm::fmaf(-1.0F, 1.0F, -0x1p-24F);
	ASSERT_TRUE(ccm::test::TrySetRoundingMode(FE_UPWARD));
	const double upper		= ccm::fma(x, x, 0x1p-53);
	const float upper_float = ccm::fmaf(-1.0F, 1.0F, -0x1p-24F);

	EXPECT_EQ(lower, 1.0);
	EXPECT_EQ(upper, 0x1.0000000000001p0);
	EXPECT_EQ(lower_float, -0x1.000002p0F);
	EXPECT_EQ(upper_float, -1.0F);
}
#endif

#if !CCMATH_TEST_CONSTEXPR_MULTIWORD_MUL
TEST(CcmathBasicTests, FmaDoubleFusedResidualRuntime)
{
	EXPECT_TRUE(same_bits(ccm::fma(0x1.ffffffffffep-1, 0x1.ffffffffffep-1, -(0x1.ffffffffffep-1 * 0x1.ffffffffffep-1)), 0x1p-88));
}
#endif

TEST(CcmathBasicTests, FmaPromotesIntegersBeforeMultiplication)
{
	EXPECT_EQ(ccm::fma(65536, 65536L, -1), 4294967295.0);
	EXPECT_EQ(ccm::fma(16777217, 1.0F, -16777216.0F), 1.0);
}

TEST(CcmathBasicTests, FmaMatchesStdStructuredFloatCases)
{
	for (const auto & input : ccm::test::samples::kFmaFloatCases)
	{
		ccm::test::ExpectTernaryMatchesStd(input.x, input.y, input.z, ccm::fmaf, static_cast<float (*)(float, float, float)>(std::fma));
	}
}

TEST(CcmathBasicTests, FmaMatchesStdStructuredDoubleCases)
{
	for (const auto & input : ccm::test::samples::kFmaDoubleCases)
	{
		ccm::test::ExpectTernaryMatchesStd(
			input.x, input.y, input.z, static_cast<double (*)(double, double, double)>(ccm::fma), static_cast<double (*)(double, double, double)>(std::fma));
	}
}

TEST(CcmathBasicTests, FmaMatchesStdLongDoubleSmokeCases)
{
	ccm::test::ExpectTernaryMatchesStd(1.0L, 2.0L, 3.0L, ccm::fmal, static_cast<long double (*)(long double, long double, long double)>(std::fma));
	ccm::test::ExpectTernaryMatchesStd(
		0x1.fffffffffffffp-1L, 0x1.fffffffffffffp-1L, -0x1.ep-2L, ccm::fmal, static_cast<long double (*)(long double, long double, long double)>(std::fma));
}

// The internal quiet (generic_fma) and signaling (public_fma) software kernels are the paths
// reached by error-free transforms and by the runtime fallback in directed rounding modes. They are
// not exercised through ccm::fma in round-to-nearest (which may use the native builtin), so test
// them directly. The double-rounding killers must be correctly rounded in every mode.
TEST(CcmathBasicTests, FmaInternalSoftwarePathsAvoidDoubleRoundingAllModes)
{
	for (const auto & input : ccm::test::samples::kFmaFloatCases)
	{
		SCOPED_TRACE(input.x);
		SCOPED_TRACE(input.y);
		SCOPED_TRACE(input.z);

		for (const int mode : ccm::test::kCcmathRoundingModes)
		{
			SCOPED_TRACE(ccm::test::RoundingModeName(mode));
			ccm::test::ForceRoundingMode force(mode);
			ASSERT_TRUE(force);

			const float x		  = runtime_value(input.x);
			const float y		  = runtime_value(input.y);
			const float z		  = runtime_value(input.z);
			const float reference = std::fmaf(x, y, z);

			ccm::test::ExpectFpEq(ccm::_internal::support::fp::public_fma<float>(x, y, z), reference);
			ccm::test::ExpectFpEq(ccm::_internal::support::fp::generic_fma<float>(x, y, z), reference);
		}
	}

	for (const auto & input : ccm::test::samples::kFmaDoubleCases)
	{
		SCOPED_TRACE(input.x);
		SCOPED_TRACE(input.y);
		SCOPED_TRACE(input.z);

		for (const int mode : ccm::test::kCcmathRoundingModes)
		{
			SCOPED_TRACE(ccm::test::RoundingModeName(mode));
			ccm::test::ForceRoundingMode force(mode);
			ASSERT_TRUE(force);

			const double x		   = runtime_value(input.x);
			const double y		   = runtime_value(input.y);
			const double z		   = runtime_value(input.z);
			const double reference = std::fma(x, y, z);

			ccm::test::ExpectFpEq(ccm::_internal::support::fp::public_fma<double>(x, y, z), reference);
			ccm::test::ExpectFpEq(ccm::_internal::support::fp::generic_fma<double>(x, y, z), reference);
		}
	}
}

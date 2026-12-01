/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "utils/std_compare.hpp"

#include <gtest/gtest.h>

#include <ccmath/__internal/support/fp/fp_bits.hpp>
#include <ccmath/__internal/types/sign.hpp>
#include <ccmath/math/basic/fabs.hpp>

#include <cfenv>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <limits>
#include <type_traits>
#include <utility>

// NOLINTBEGIN

#include <ccmath/__internal/predef/compiler_suppression/gcc_compiler_suppression.hpp>
#include <ccmath/__internal/predef/compiler_suppression/msvc_compiler_suppression.hpp>

// TODO(IanP): MSVC 4756 overflow in constant arithmetic on int abs edge cases.
CCM_DISABLE_MSVC_WARNING(4756) // 4756: overflow in constant arithmetic

namespace
{

	using testing::TestWithParam;
	using testing::ValuesIn;

	template <typename T>
	struct AbsTestParams
	{
		T input{};
		T expected{};
	};

	const std::vector<AbsTestParams<double>> kAbsDoubleTestParams{

		// Floating point whole values
		{1.0, std::abs(1.0)},
		{-1.0, std::abs(-1.0)},
		{2.0, std::abs(2.0)},
		{-2.0, std::abs(-2.0)},
		{4.0, std::abs(4.0)},
		{-4.0, std::abs(-4.0)},
		{8.0, std::abs(8.0)},
		{-8.0, std::abs(-8.0)},
		{16.0, std::abs(16.0)},
		{-16.0, std::abs(-16.0)},
		{32.0, std::abs(32.0)},
		{-32.0, std::abs(-32.0)},

		// Testing zeroes
		{0.0, std::abs(0.0)},
		{-0.0, std::abs(-0.0)},

		// Floating point non-whole values
		{1.12345, std::abs(1.12345)},
		{-1.12345, std::abs(1.12345)},
		{74.5928, std::abs(74.5928)},
		{-74.5928, std::abs(-74.5928)},

		// Edge cases
		{std::numeric_limits<double>::min(), std::abs(std::numeric_limits<double>::min())},
		{std::numeric_limits<double>::max(), std::abs(std::numeric_limits<double>::max())},
		{std::numeric_limits<double>::denorm_min(), std::abs(std::numeric_limits<double>::denorm_min())},
		{-std::numeric_limits<double>::denorm_min(), std::abs(-std::numeric_limits<double>::denorm_min())},
		{std::numeric_limits<double>::infinity(), std::abs(std::numeric_limits<double>::infinity())},
		{-std::numeric_limits<double>::infinity(), std::abs(-std::numeric_limits<double>::infinity())},
		{-std::numeric_limits<double>::max() * 10, std::abs(-std::numeric_limits<double>::max() * 10)},
		{std::numeric_limits<double>::max() * 10, std::abs(std::numeric_limits<double>::max() * 10)},
		{std::numeric_limits<double>::quiet_NaN(), std::abs(std::numeric_limits<double>::quiet_NaN())},
	};

	const std::vector<AbsTestParams<float>> kAbsFloatTestParams{

		// Floating point whole values
		{1.0F, std::abs(1.0F)},
		{-1.0F, std::abs(-1.0F)},
		{2.0F, std::abs(2.0F)},
		{-2.0F, std::abs(-2.0F)},
		{4.0F, std::abs(4.0F)},
		{-4.0F, std::abs(-4.0F)},
		{8.0F, std::abs(8.0F)},
		{-8.0F, std::abs(-8.0F)},
		{16.0F, std::abs(16.0F)},
		{-16.0F, std::abs(-16.0F)},
		{32.0F, std::abs(32.0F)},
		{-32.0F, std::abs(-32.0F)},

		// Testing zeroes
		{0.0F, std::abs(0.0F)},
		{-0.0F, std::abs(-0.0F)},

		// Floating point non-whole values
		{1.12345F, std::abs(1.12345F)},
		{-1.12345F, std::abs(1.12345F)},
		{74.5928F, std::abs(74.5928F)},
		{-74.5928F, std::abs(-74.5928F)},

		// Edge cases
		{std::numeric_limits<float>::min(), std::abs(std::numeric_limits<float>::min())},
		{std::numeric_limits<float>::max(), std::abs(std::numeric_limits<float>::max())},
		{std::numeric_limits<float>::denorm_min(), std::abs(std::numeric_limits<float>::denorm_min())},
		{-std::numeric_limits<float>::denorm_min(), std::abs(-std::numeric_limits<float>::denorm_min())},
		{std::numeric_limits<float>::infinity(), std::abs(std::numeric_limits<float>::infinity())},
		{-std::numeric_limits<float>::infinity(), std::abs(-std::numeric_limits<float>::infinity())},
		{-std::numeric_limits<float>::max() * 10, std::abs(-std::numeric_limits<float>::max() * 10)},
		{std::numeric_limits<float>::max() * 10, std::abs(std::numeric_limits<float>::max() * 10)},
		{std::numeric_limits<float>::quiet_NaN(), std::abs(std::numeric_limits<float>::quiet_NaN())},
	};

	const std::vector<AbsTestParams<long double>> kAbsLongDoubleTestParams{

		// Floating point whole values
		{1.0L, std::abs(1.0L)},
		{-1.0L, std::abs(-1.0L)},
		{2.0L, std::abs(2.0L)},
		{-2.0L, std::abs(-2.0L)},
		{4.0L, std::abs(4.0L)},
		{-4.0L, std::abs(-4.0L)},
		{8.0L, std::abs(8.0L)},
		{-8.0L, std::abs(-8.0L)},
		{16.0L, std::abs(16.0L)},
		{-16.0L, std::abs(-16.0L)},
		{32.0L, std::abs(32.0L)},
		{-32.0L, std::abs(-32.0L)},

		// Testing zeroes
		{0.0L, std::abs(0.0L)},
		{-0.0L, std::abs(-0.0L)},

		// Floating point non-whole values
		{1.12345L, std::abs(1.12345L)},
		{-1.12345L, std::abs(1.12345L)},
		{74.5928L, std::abs(74.5928L)},
		{-74.5928L, std::abs(-74.5928L)},

		// Edge cases
		{std::numeric_limits<long double>::min(), std::abs(std::numeric_limits<long double>::min())},
		{std::numeric_limits<long double>::max(), std::abs(std::numeric_limits<long double>::max())},
		{std::numeric_limits<long double>::denorm_min(), std::abs(std::numeric_limits<long double>::denorm_min())},
		{-std::numeric_limits<long double>::denorm_min(), std::abs(-std::numeric_limits<long double>::denorm_min())},
		{std::numeric_limits<long double>::infinity(), std::abs(std::numeric_limits<long double>::infinity())},
		{-std::numeric_limits<long double>::infinity(), std::abs(-std::numeric_limits<long double>::infinity())},
		{-std::numeric_limits<long double>::max() * 10, std::abs(-std::numeric_limits<long double>::max() * 10)},
		{std::numeric_limits<long double>::max() * 10, std::abs(std::numeric_limits<long double>::max() * 10)},
		{std::numeric_limits<long double>::quiet_NaN(), std::abs(std::numeric_limits<long double>::quiet_NaN())},
	};

	const std::vector<AbsTestParams<int>> kAbsIntTestParams{

		{1, std::abs(1)},
		{-1, std::abs(-1)},
		{2, std::abs(2)},
		{-2, std::abs(-2)},
		{4, std::abs(4)},
		{-4, std::abs(-4)},
		{8, std::abs(8)},
		{-8, std::abs(-8)},
		{16, std::abs(16)},
		{-16, std::abs(-16)},
		{32, std::abs(32)},
		{-32, std::abs(-32)},

		// Testing zeroes
		{0, std::abs(0)},

		// Edge cases
		// TODO(IanP): int max and denorm_min rows trip aggressive compiler warnings on some toolchains.
		{std::numeric_limits<int>::max(), std::abs(std::numeric_limits<int>::max())},
		{std::numeric_limits<int>::denorm_min(), std::abs(std::numeric_limits<int>::denorm_min())},
		{-std::numeric_limits<int>::denorm_min(), std::abs(-std::numeric_limits<int>::denorm_min())},
		{std::numeric_limits<int>::infinity(), std::abs(std::numeric_limits<int>::infinity())},
		{-std::numeric_limits<int>::infinity(), std::abs(-std::numeric_limits<int>::infinity())},
		//{ -std::numeric_limits<int>::max() * 10, std::abs(-std::numeric_limits<int>::max() * 10) },
		//{ std::numeric_limits<int>::max() * 10, std::abs(std::numeric_limits<int>::max() * 10) },
	};

} // namespace

class CcmathAbsDoubleTests : public TestWithParam<AbsTestParams<double>>
{};

class CcmathAbsFloatTests : public TestWithParam<AbsTestParams<float>>
{};

class CcmathAbsLongDoubleTests : public TestWithParam<AbsTestParams<long double>>
{};

class CcmathAbsIntTests : public TestWithParam<AbsTestParams<int>>
{};

INSTANTIATE_TEST_SUITE_P(AbsDoubleTests, CcmathAbsDoubleTests, ValuesIn(kAbsDoubleTestParams));
INSTANTIATE_TEST_SUITE_P(AbsFloatTests, CcmathAbsFloatTests, ValuesIn(kAbsFloatTestParams));
INSTANTIATE_TEST_SUITE_P(AbsLongDoubleTests, CcmathAbsLongDoubleTests, ValuesIn(kAbsLongDoubleTestParams));
INSTANTIATE_TEST_SUITE_P(AbsIntTests, CcmathAbsIntTests, ValuesIn(kAbsIntTestParams));

TEST_P(CcmathAbsDoubleTests, AbsWithDoubleReturnsAppropriateValue)
{
	// Arrange
	const auto & param{GetParam()};

	// Act
	const auto actual{ccm::abs(param.input)};

	ccm::test::ExpectSameAsStd(actual, param.expected);
}

TEST_P(CcmathAbsFloatTests, AbsWithFloatReturnsAppropriateValue)
{
	// Arrange
	const auto & param{GetParam()};

	// Act
	const auto actual{ccm::abs(param.input)};

	ccm::test::ExpectSameAsStd(actual, param.expected);
}

TEST_P(CcmathAbsLongDoubleTests, AbsWithLongDoubleReturnsAppropriateValue)
{
	// Arrange
	const auto & param{GetParam()};

	// Act
	const auto actual{ccm::abs(param.input)};

	ccm::test::ExpectSameAsStd(actual, param.expected);
}

TEST_P(CcmathAbsIntTests, AbsWithIntReturnsAppropriateValue)
{
	// Arrange
	const auto & param{GetParam()};

	// Act
	const auto actual{ccm::abs(param.input)};

	ccm::test::ExpectSameAsStd(actual, param.expected);
}

TEST(CcmathBasicTests, CcmAbsCanBeEvaluatedAtCompileTime)
{
	constexpr auto abs{ccm::abs(1)};
	static_assert(abs == 1, "abs has failed testing that it is static_assert-able!");
	// Integer abs avoids compiler builtins, so it must stay constexpr on every compiler even
	// where __builtin_abs and __builtin_llabs are not usable in constant evaluation.
	static_assert(ccm::abs(-1) == 1);
	static_assert(ccm::abs(-1LL) == 1LL);
	static_assert(ccm::abs(static_cast<signed char>(-5)) == 5);
	static_assert(ccm::abs(static_cast<short>(-5)) == 5);
	static_assert(ccm::fabs(-2.0) == 2.0);
	static_assert(ccm::fabsf(-2.0F) == 2.0F);
	EXPECT_EQ(ccm::fabsl(-2.0L), 2.0L);
}

namespace
{

	template <typename T, typename = void>
	struct AbsAccepts : std::false_type
	{};

	template <typename T>
	struct AbsAccepts<T, std::void_t<decltype(ccm::abs(std::declval<T>()))>> : std::true_type
	{};

} // namespace

TEST(CcmathBasicTests, IntegerAbsHasTheStandardOverloadSet)
{
	static_assert(std::is_same_v<decltype(ccm::abs(0)), int>);
	static_assert(std::is_same_v<decltype(ccm::abs(0L)), long>);
	static_assert(std::is_same_v<decltype(ccm::abs(0LL)), long long>);
	static_assert(std::is_same_v<decltype(ccm::labs(0L)), long>);
	static_assert(std::is_same_v<decltype(ccm::llabs(0LL)), long long>);

	// Types narrower than int reach abs(int) by integral promotion.
	static_assert(std::is_same_v<decltype(ccm::abs(static_cast<signed char>(0))), int>);
	static_assert(std::is_same_v<decltype(ccm::abs(static_cast<short>(0))), int>);
	static_assert(std::is_same_v<decltype(ccm::abs(static_cast<unsigned char>(0))), int>);
	static_assert(std::is_same_v<decltype(ccm::abs(false)), int>);
	static_assert(ccm::abs(std::numeric_limits<signed char>::min()) == -static_cast<int>(std::numeric_limits<signed char>::min()));
	static_assert(ccm::abs(std::numeric_limits<short>::min()) == -static_cast<int>(std::numeric_limits<short>::min()));
	static_assert(ccm::abs(static_cast<unsigned char>(200)) == 200);
	static_assert(ccm::abs(true) == 1);

	// [c.math.abs] paragraph 3: an unsigned argument that cannot promote to int is ill-formed.
#ifdef CCM_CONFIG_NONSTANDARD_EXTENSIONS
	static_assert(AbsAccepts<unsigned int>::value);
	static_assert(AbsAccepts<unsigned long>::value);
	static_assert(AbsAccepts<unsigned long long>::value);
#else
	static_assert(!AbsAccepts<unsigned int>::value);
	static_assert(!AbsAccepts<unsigned long>::value);
	static_assert(!AbsAccepts<unsigned long long>::value);
#endif
	static_assert(AbsAccepts<unsigned char>::value);
	static_assert(AbsAccepts<int>::value);
	static_assert(AbsAccepts<double>::value);

	EXPECT_EQ(ccm::abs(std::numeric_limits<short>::min()), std::abs(std::numeric_limits<short>::min()));
	EXPECT_EQ(ccm::abs(std::numeric_limits<signed char>::min()), std::abs(std::numeric_limits<signed char>::min()));
}

namespace
{

	struct KernelAbs
	{
		template <typename T>
		constexpr T operator()(T num) const
		{
			return ccm::_internal::gen::abs(num);
		}
	};

	struct PublicAbs
	{
		template <typename T>
		constexpr T operator()(T num) const
		{
			return ccm::abs(num);
		}
	};

	template <typename T, typename AbsFn>
	constexpr bool OnlyClearsTheSignBit(AbsFn abs_fn)
	{
		using FPBits_t = ccm::_internal::support::fp::FPBits<T>;
		using Sign	   = ccm::_internal::types::Sign;

		const FPBits_t positive[]{
			FPBits_t::zero(Sign::POS),
			FPBits_t::min_subnormal(Sign::POS),
			FPBits_t::max_subnormal(Sign::POS),
			FPBits_t::min_normal(Sign::POS),
			FPBits_t::one(Sign::POS),
			FPBits_t::max_normal(Sign::POS),
			FPBits_t::inf(Sign::POS),
			FPBits_t::quiet_nan(Sign::POS),
			FPBits_t::quiet_nan(Sign::POS, 0x1234),
			FPBits_t::signaling_nan(Sign::POS),
			FPBits_t::signaling_nan(Sign::POS, 0x55),
		};
		const FPBits_t negative[]{
			FPBits_t::zero(Sign::NEG),
			FPBits_t::min_subnormal(Sign::NEG),
			FPBits_t::max_subnormal(Sign::NEG),
			FPBits_t::min_normal(Sign::NEG),
			FPBits_t::one(Sign::NEG),
			FPBits_t::max_normal(Sign::NEG),
			FPBits_t::inf(Sign::NEG),
			FPBits_t::quiet_nan(Sign::NEG),
			FPBits_t::quiet_nan(Sign::NEG, 0x1234),
			FPBits_t::signaling_nan(Sign::NEG),
			FPBits_t::signaling_nan(Sign::NEG, 0x55),
		};

		for (std::size_t i = 0; i < std::size(positive); ++i)
		{
			// MSVC 19.40 and 19.50 were observed to quiet a float signaling NaN in constant evaluation.
			const FPBits_t expected(positive[i].get_val());
			if (FPBits_t(abs_fn(positive[i].get_val())) != expected || FPBits_t(abs_fn(negative[i].get_val())) != expected)
			{
				return false;
			}
		}

		return true;
	}

	template <typename T, typename AbsFn>
	void ExpectSignalingNanPassesThroughQuietly(AbsFn abs_fn)
	{
		using FPBits_t = ccm::_internal::support::fp::FPBits<T>;
		using Sign	   = ccm::_internal::types::Sign;

		// A volatile payload keeps the NaN out of constant evaluation.
		volatile unsigned int payload = 0x55;
		const T input				  = FPBits_t::signaling_nan(Sign::NEG, static_cast<typename FPBits_t::storage_type>(payload)).get_val();

		std::feclearexcept(FE_ALL_EXCEPT);
		const T actual	 = abs_fn(input);
		const int raised = std::fetestexcept(FE_ALL_EXCEPT);

		EXPECT_EQ(raised, 0);
		EXPECT_TRUE(FPBits_t(actual) == FPBits_t::signaling_nan(Sign::POS, 0x55));
	}

} // namespace

TEST(CcmathAbsKernelTests, GenericKernelOnlyClearsTheSignBit)
{
	static_assert(OnlyClearsTheSignBit<float>(KernelAbs{}));
	static_assert(OnlyClearsTheSignBit<double>(KernelAbs{}));
	static_assert(OnlyClearsTheSignBit<long double>(KernelAbs{}));
	EXPECT_TRUE(OnlyClearsTheSignBit<float>(KernelAbs{}));
	EXPECT_TRUE(OnlyClearsTheSignBit<double>(KernelAbs{}));
	EXPECT_TRUE(OnlyClearsTheSignBit<long double>(KernelAbs{}));
}

TEST(CcmathAbsKernelTests, PublicAbsOnlyClearsTheSignBit)
{
	static_assert(OnlyClearsTheSignBit<float>(PublicAbs{}));
	static_assert(OnlyClearsTheSignBit<double>(PublicAbs{}));
	static_assert(OnlyClearsTheSignBit<long double>(PublicAbs{}));
	EXPECT_TRUE(OnlyClearsTheSignBit<float>(PublicAbs{}));
	EXPECT_TRUE(OnlyClearsTheSignBit<double>(PublicAbs{}));
	EXPECT_TRUE(OnlyClearsTheSignBit<long double>(PublicAbs{}));
}

TEST(CcmathAbsKernelTests, SignalingNanRaisesNoException)
{
	ExpectSignalingNanPassesThroughQuietly<float>(KernelAbs{});
	ExpectSignalingNanPassesThroughQuietly<double>(KernelAbs{});
	ExpectSignalingNanPassesThroughQuietly<long double>(KernelAbs{});
	ExpectSignalingNanPassesThroughQuietly<float>(PublicAbs{});
	ExpectSignalingNanPassesThroughQuietly<double>(PublicAbs{});
	ExpectSignalingNanPassesThroughQuietly<long double>(PublicAbs{});
}

// NOLINTEND

CCM_RESTORE_MSVC_WARNING()

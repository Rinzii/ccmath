/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "ccmath/__internal/cpp/cstdint.hpp"
#include "ccmath/__internal/cpp/limits.hpp"
#include "ccmath/__internal/cpp/type_traits.hpp"
#include "ccmath/__internal/math/accel/scalar.hpp"
#include "ccmath/__internal/math/accel/simd.hpp"
#include "ccmath/__internal/support/bits.hpp"
#include "ccmath/__internal/support/fp/cast.hpp"
#include "ccmath/__internal/support/fp/fp_bits.hpp"
#include "ccmath/__internal/support/fp/nearest_integer.hpp"
#include "ccmath/__internal/support/fp/ops/add.hpp"
#include "ccmath/__internal/support/fp/ops/mul.hpp"
#include "ccmath/__internal/support/fp/ops/sub.hpp"
#include "ccmath/__internal/support/integral_constant.hpp"
#include "ccmath/__internal/support/math_support.hpp"
#include "ccmath/__internal/support/multiply_add.hpp"
#include "ccmath/__internal/support/poly_eval.hpp"
#include "ccmath/__internal/support/type_traits.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint> // IWYU pragma: keep
#include <limits>
#include <type_traits>

namespace
{
	namespace cpp = ccm::_internal::cpp;

	template <typename T>
	constexpr bool matches_platform()
	{
		using Limits   = cpp::numeric_limits<T>;
		using Standard = std::numeric_limits<T>;
		static_assert(cpp::is_integral_v<const T> == std::is_integral_v<T>);
		static_assert(cpp::is_floating_point_v<volatile T> == std::is_floating_point_v<T>);
		static_assert(cpp::is_arithmetic_v<T> == std::is_arithmetic_v<T>);
		static_assert(cpp::is_signed_v<T> == std::is_signed_v<T>);
		static_assert(cpp::is_unsigned_v<T> == std::is_unsigned_v<T>);
		static_assert(Limits::digits == Standard::digits);
		static_assert(Limits::min() == Standard::min());
		static_assert(Limits::max() == Standard::max());

		if constexpr (std::is_floating_point_v<T>)
		{
			static_assert(Limits::epsilon() == Standard::epsilon());
			static_assert(Limits::min_exponent == Standard::min_exponent);
			static_assert(Limits::max_exponent == Standard::max_exponent);
			static_assert(Limits::is_iec559 == Standard::is_iec559);
		}
		else if constexpr (!std::is_same_v<T, bool>)
		{
			static_assert(std::is_same_v<cpp::make_signed_t<const T>, std::make_signed_t<const T>>);
			static_assert(std::is_same_v<cpp::make_unsigned_t<volatile T>, std::make_unsigned_t<volatile T>>);
		}

		return true;
	}

	template <typename... Types>
	constexpr bool match_platform_types()
	{
		return (matches_platform<Types>() && ...);
	}

	template <typename T>
	[[nodiscard]] constexpr T trailing_ones_ref(std::size_t count)
	{
		constexpr std::size_t digits = std::numeric_limits<T>::digits;
		if (count == 0)
		{
			return T(0);
		}

		if (count == digits)
		{
			return std::numeric_limits<T>::max();
		}

		return static_cast<T>((T(1) << count) - T(1));
	}

	template <typename T>
	[[nodiscard]] constexpr T leading_ones_ref(std::size_t count)
	{
		constexpr std::size_t digits = std::numeric_limits<T>::digits;
		if (count == 0)
		{
			return T(0);
		}

		if (count == digits)
		{
			return std::numeric_limits<T>::max();
		}

		return static_cast<T>(~trailing_ones_ref<T>(digits - count));
	}

	template <typename T, std::size_t Count = 0>
	void expect_masks_for_all_counts()
	{
		EXPECT_EQ((ccm::_internal::support::mask_trailing_ones<T, Count>()), trailing_ones_ref<T>(Count));
		EXPECT_EQ((ccm::_internal::support::mask_leading_ones<T, Count>()), leading_ones_ref<T>(Count));

		if constexpr (Count < std::numeric_limits<T>::digits)
		{
			expect_masks_for_all_counts<T, Count + 1>();
		}
	}

	template <typename Pack>
	void check_math_pack()
	{
		using T						= typename Pack::value_type;
		constexpr std::size_t count = Pack::lanes;
		std::array<T, count + 1> inputs{};

		for (std::size_t i = 0; i < count; ++i)
		{
			const T magnitude = static_cast<T>(i + 1);
			inputs[i + 1]	  = i % 2 == 0 ? -magnitude : magnitude;
		}

		const auto x = Pack::load(inputs.data() + 1);
		EXPECT_EQ(x.first(), inputs[1]);
		const auto one		  = Pack::splat(T{1});
		const auto two		  = Pack::splat(T{2});
		const auto positive	  = abs(select(x < one, one, x) - one);
		const auto polynomial = ccm::_internal::support::polyeval(x, one, two, one, two);
		const auto piecewise  = select(x < one, abs(x) / two, positive * two + one);

		std::array<T, count + 1> values{};
		piecewise.store(values.data() + 1);
		EXPECT_EQ(values.front(), T{0});

		for (std::size_t i = 1; i <= count; ++i)
		{
			const T v = inputs[i];
			EXPECT_EQ(values[i], v < 1 ? -v / 2 : (v - 1) * 2 + 1);
		}

		polynomial.store(values.data() + 1);

		for (std::size_t i = 1; i <= count; ++i)
		{
			const T v = inputs[i];
			EXPECT_EQ(values[i], 1 + v * (2 + v * (1 + v * 2)));
		}

		if constexpr (Pack::has_fma)
		{
			constexpr T step	= std::is_same_v<T, float> ? 0x1p-13F : 0x1p-27;
			const auto residual = multiply_add(Pack::splat(T{1} + step), Pack::splat(T{1} - step), Pack::splat(-T{1}));
			EXPECT_EQ(residual.first(), -step * step);
		}
	}
} // namespace

TEST(CcmathInternalSupportTests, PlatformTypes)
{
	static_assert(std::is_same_v<cpp::size_t, std::size_t>);
	static_assert(std::is_same_v<cpp::uint8_t, std::uint8_t>);
	static_assert(std::is_same_v<cpp::uint16_t, std::uint16_t>);
	static_assert(std::is_same_v<cpp::int32_t, std::int32_t>);
	static_assert(std::is_same_v<cpp::uint32_t, std::uint32_t>);
	static_assert(std::is_same_v<cpp::int64_t, std::int64_t>);
	static_assert(std::is_same_v<cpp::uint64_t, std::uint64_t>);
	static_assert(std::is_same_v<cpp::int_fast32_t, std::int_fast32_t>);
	static_assert(std::is_same_v<cpp::uintmax_t, std::uintmax_t>);
	static_assert(match_platform_types<bool, char, signed char, unsigned char, wchar_t, char16_t, char32_t>());
	static_assert(match_platform_types<short, unsigned short, int, unsigned, long, unsigned long, long long, unsigned long long>());
	static_assert(match_platform_types<float, double, long double>());
	static_assert(std::is_same_v<cpp::common_type_t<const short, float, long double>, long double>);
	static_assert(std::is_same_v<cpp::common_type_t<int &, const int &>, int>);
	static_assert(!cpp::is_integral_v<int &> && !cpp::is_arithmetic_v<void>);
#ifdef CCM_TYPES_HAS_INT128
	static_assert(cpp::is_integral_v<__int128_t> == std::is_integral_v<__int128_t>);
	static_assert(cpp::is_unsigned_v<__uint128_t> == std::is_unsigned_v<__uint128_t>);
#endif
}

TEST(CcmathInternalSupportTests, ArithmeticTraits)
{
	namespace traits = ccm::_internal::support::traits;
	using Constant	 = traits::integral_constant<int, 7>;

	static_assert(std::is_same_v<Constant::type, Constant>);
	static_assert(std::is_same_v<Constant::value_type, int>);
	static_assert(Constant::value == 7 && Constant{}() == 7 && Constant{} == 7);
	static_assert(traits::true_type{} && !traits::false_type{});
	static_assert(traits::ccm_is_floating_point_v<const volatile float>);
	static_assert(traits::ccm_is_floating_point_v<double>);
	static_assert(traits::ccm_is_floating_point_v<long double>);
	static_assert(!traits::ccm_is_floating_point_v<int>);
	static_assert(!traits::ccm_is_floating_point_v<float &>);
	static_assert(!traits::ccm_is_floating_point_v<void>);
	static_assert(!traits::ccm_is_floating_point_v<double *>);
	static_assert(!traits::ccm_is_unsigned_v<void>);
	static_assert(!traits::ccm_is_unsigned_v<std::false_type>);
	static_assert(!traits::ccm_is_unsigned_v<double>);
	static_assert(traits::ccm_is_signed_v<const double>);
	static_assert(traits::ccm_is_signed_v<volatile int>);
	static_assert(traits::ccm_is_unsigned_v<const unsigned char>);
	static_assert(traits::ccm_is_unsigned_v<bool>);
	static_assert(std::is_same_v<traits::ccm_make_unsigned_t<long>, unsigned long>);
	static_assert(std::is_same_v<traits::ccm_make_signed_t<unsigned long>, long>);
#ifdef CCM_TYPES_HAS_INT128
	static_assert(traits::ccm_is_integral_v<const __int128_t>);
	static_assert(traits::ccm_is_signed_v<__int128_t>);
	static_assert(traits::ccm_is_unsigned_v<volatile __uint128_t>);
	static_assert(std::is_same_v<traits::ccm_make_unsigned_t<__int128_t>, __uint128_t>);
	static_assert(std::is_same_v<traits::ccm_make_signed_t<__uint128_t>, __int128_t>);
#endif
}

TEST(CcmathInternalSupportTests, BitCountsRespectWordWidth)
{
	namespace support = ccm::_internal::support;
	static_assert(support::countl_zero(std::uint8_t{0}) == 8);
	static_assert(support::countr_zero(std::uint8_t{0}) == 8);
	static_assert(support::countl_one(std::uint8_t{0xff}) == 8);
	static_assert(support::countr_one(std::uint8_t{0xff}) == 8);
	static_assert(support::countl_one(std::uint8_t{0xc7}) == 2);
	static_assert(support::countr_one(std::uint8_t{0xc7}) == 3);
	static_assert(support::popcount(std::uint8_t{0xc7}) == 5);
	static_assert(support::popcount(0x8000000000000001ULL) == 2);
	static_assert(support::rotl(std::uint8_t{0x81}, 9) == 0x03);
	static_assert(support::rotr(std::uint8_t{0x81}, -1) == 0x03);
	static_assert(support::rotr(std::uint64_t{1}, 65) == (std::uint64_t{1} << 63));
	static_assert(support::rotl(1U, std::numeric_limits<int>::min()) == 1U);

#ifdef CCM_TYPES_HAS_INT128
	constexpr __uint128_t high = __uint128_t{1} << 127;
	static_assert(support::countl_zero(__uint128_t{1}) == 127);
	static_assert(support::countr_zero(high) == 127);
	static_assert(support::bit_width(high) == 128);
	static_assert(support::popcount(high | 1U) == 2);
	static_assert(support::rotl(high, 1) == 1);
	static_assert(support::rotr(__uint128_t{1}, 1) == high);
#endif
}

TEST(CcmathInternalSupportTests, RuntimeBitScansRespectWordWidth)
{
	namespace support = ccm::_internal::support;
	const auto check  = [](auto zero)
	{
		using Word			= decltype(zero);
		constexpr int width = std::numeric_limits<Word>::digits;
		volatile Word word	= zero;
		EXPECT_EQ(support::countl_zero(word), width);
		EXPECT_EQ(support::countr_zero(word), width);

		for (int i = 0; i < width; ++i)
		{
			word = static_cast<Word>(Word{1} << i);
			EXPECT_EQ(support::countl_zero(word), width - 1 - i);
			EXPECT_EQ(support::countr_zero(word), i);
		}
	};

	check(std::uint8_t{});
	check(std::uint16_t{});
	check(std::uint32_t{});
	check(std::uint64_t{});
}

TEST(CcmathInternalSupportTests, FloatingPointConversionsAndArithmetic)
{
	namespace fp = ccm::_internal::support::fp;
	static_assert(fp::cast<float>(1.25) == 1.25F);
	static_assert(fp::cast<double>(1.5F) == 1.5);
	static_assert(fp::op::add<float>(1.25, 0.5) == 1.75F);
	static_assert(fp::op::sub<float>(1.25, 0.5) == 0.75F);
	static_assert(fp::op::mul<float>(1.25, -0.5) == -0.625F);
	static_assert(fp::op::sub<double>(1.0, -2.0) == 3.0);
	static_assert(fp::op::add<double>(-1.0, 2.0) == 1.0);
	static_assert(fp::op::add<float>(2.0, 0.0) == 2.0F);
	static_assert(fp::op::sub<float>(0.0, 2.0) == -2.0F);
	static_assert(fp::op::sub<double>(1.0, std::numeric_limits<double>::infinity()) == -std::numeric_limits<double>::infinity());

	constexpr double denorm = std::numeric_limits<double>::denorm_min();
	constexpr double normal = std::numeric_limits<double>::min();
	static_assert(fp::op::add<double>(denorm, denorm) == 2 * denorm);
	static_assert(fp::op::sub<double>(normal, denorm) == normal - denorm);

	volatile double zero = -0.0;
	EXPECT_TRUE(std::signbit(fp::cast<float>(zero)));
	EXPECT_TRUE(std::signbit(fp::op::add<double>(zero, -0.0)));
	EXPECT_FALSE(std::signbit(fp::op::sub<double>(0.0, zero)));
	EXPECT_TRUE(std::signbit(fp::op::mul<float>(zero, 2.0)));
	EXPECT_EQ(fp::op::sub<double>(zero, 1.0), -1.0);
	EXPECT_EQ(fp::op::add<double>(zero, 1.0), 1.0);
}

TEST(CcmathInternalSupportTests, NearestIntegerAtOffsetBoundaries)
{
	using ccm::_internal::support::fp::nearest_integer;

	static_assert(nearest_integer(0x1p23F + 1.0F) == 0x1p23F + 1.0F);
	static_assert(nearest_integer(-0x1p52 - 1.0) == -0x1p52 - 1.0);
	static_assert(nearest_integer(-0x1p22F - 0.5F) == -0x1p22F);
	static_assert(nearest_integer(0x1p51 + 1.5) == 0x1p51 + 2.0);

	for (const double sign : {-1.0, 1.0})
	{
		volatile double above_half		   = sign * 0x1.0000000000001p-1;
		volatile double below_three_halves = sign * 0x1.7ffffffffffffp+0;
		EXPECT_EQ(nearest_integer(above_half), sign);
		EXPECT_EQ(nearest_integer(below_three_halves), sign);

		volatile double x = sign * (0x1p51 - 0.25);
		volatile float y  = static_cast<float>(sign) * (0x1p22F - 0.25F);
		EXPECT_EQ(nearest_integer(x), sign * 0x1p51);
		EXPECT_EQ(nearest_integer(y), static_cast<float>(sign) * 0x1p22F);
	}
}

TEST(CcmathInternalSupportTests, AddOverflowUint8MatchesReferenceExhaustively)
{
	for (int lhs = 0; lhs <= 0xFF; ++lhs)
	{
		for (int rhs = 0; rhs <= 0xFF; ++rhs)
		{
			std::uint8_t out	= 0;
			const bool overflow = ccm::_internal::support::add_overflow<std::uint8_t>(static_cast<std::uint8_t>(lhs), static_cast<std::uint8_t>(rhs), out);
			const std::uint16_t expected = static_cast<std::uint16_t>(lhs + rhs);

			EXPECT_EQ(out, static_cast<std::uint8_t>(expected));
			EXPECT_EQ(overflow, expected > std::numeric_limits<std::uint8_t>::max());
		}
	}
}

TEST(CcmathInternalSupportTests, SubOverflowUint8MatchesReferenceExhaustively)
{
	for (int lhs = 0; lhs <= 0xFF; ++lhs)
	{
		for (int rhs = 0; rhs <= 0xFF; ++rhs)
		{
			std::uint8_t out	= 0;
			const bool overflow = ccm::_internal::support::sub_overflow<std::uint8_t>(static_cast<std::uint8_t>(lhs), static_cast<std::uint8_t>(rhs), out);
			const bool expected_overflow = lhs < rhs;

			EXPECT_EQ(out, static_cast<std::uint8_t>(lhs - rhs));
			EXPECT_EQ(overflow, expected_overflow);
		}
	}
}

TEST(CcmathInternalSupportTests, AddOverflowInt8MatchesReferenceExhaustively)
{
	for (int lhs = std::numeric_limits<std::int8_t>::min(); lhs <= std::numeric_limits<std::int8_t>::max(); ++lhs)
	{
		for (int rhs = std::numeric_limits<std::int8_t>::min(); rhs <= std::numeric_limits<std::int8_t>::max(); ++rhs)
		{
			std::int8_t out		= 0;
			const bool overflow = ccm::_internal::support::add_overflow<std::int8_t>(static_cast<std::int8_t>(lhs), static_cast<std::int8_t>(rhs), out);
			const int expected	= lhs + rhs;
			const bool expected_overflow = expected < std::numeric_limits<std::int8_t>::min() || expected > std::numeric_limits<std::int8_t>::max();

			EXPECT_EQ(overflow, expected_overflow);
			if (!expected_overflow)
			{
				EXPECT_EQ(out, static_cast<std::int8_t>(expected));
			}
		}
	}
}

TEST(CcmathInternalSupportTests, SubOverflowInt8MatchesReferenceExhaustively)
{
	for (int lhs = std::numeric_limits<std::int8_t>::min(); lhs <= std::numeric_limits<std::int8_t>::max(); ++lhs)
	{
		for (int rhs = std::numeric_limits<std::int8_t>::min(); rhs <= std::numeric_limits<std::int8_t>::max(); ++rhs)
		{
			std::int8_t out		= 0;
			const bool overflow = ccm::_internal::support::sub_overflow<std::int8_t>(static_cast<std::int8_t>(lhs), static_cast<std::int8_t>(rhs), out);
			const int expected	= lhs - rhs;
			const bool expected_overflow = expected < std::numeric_limits<std::int8_t>::min() || expected > std::numeric_limits<std::int8_t>::max();

			EXPECT_EQ(overflow, expected_overflow);
			if (!expected_overflow)
			{
				EXPECT_EQ(out, static_cast<std::int8_t>(expected));
			}
		}
	}
}

TEST(CcmathInternalSupportTests, AddWithCarryUint8MatchesReferenceExhaustively)
{
	for (int lhs = 0; lhs <= 0xFF; ++lhs)
	{
		for (int rhs = 0; rhs <= 0xFF; ++rhs)
		{
			for (std::uint8_t carry_in : {static_cast<std::uint8_t>(0), static_cast<std::uint8_t>(1)})
			{
				std::uint8_t carry_out = 0;
				const std::uint8_t actual =
					ccm::_internal::support::add_with_carry<std::uint8_t>(static_cast<std::uint8_t>(lhs), static_cast<std::uint8_t>(rhs), carry_in, carry_out);

				const auto expected = static_cast<unsigned>(lhs) + static_cast<unsigned>(rhs) + static_cast<unsigned>(carry_in);
				EXPECT_EQ(actual, static_cast<std::uint8_t>(expected));
				EXPECT_EQ(carry_out, expected > std::numeric_limits<std::uint8_t>::max() ? 1U : 0U);
			}
		}
	}
}

TEST(CcmathInternalSupportTests, SubWithBorrowUint8MatchesReferenceExhaustively)
{
	for (int lhs = 0; lhs <= 0xFF; ++lhs)
	{
		for (int rhs = 0; rhs <= 0xFF; ++rhs)
		{
			for (std::uint8_t borrow_in : {static_cast<std::uint8_t>(0), static_cast<std::uint8_t>(1)})
			{
				std::uint8_t borrow_out	  = 0;
				const std::uint8_t actual = ccm::_internal::support::sub_with_borrow<std::uint8_t>(
					static_cast<std::uint8_t>(lhs), static_cast<std::uint8_t>(rhs), borrow_in, borrow_out);

				const int expected = lhs - rhs - borrow_in;
				EXPECT_EQ(actual, static_cast<std::uint8_t>(expected));
				EXPECT_EQ(borrow_out, expected < 0 ? 1U : 0U);
			}
		}
	}
}

TEST(CcmathInternalSupportTests, AddWithCarryUint64MatchesBoundaryCases)
{
	struct case_data
	{
		std::uint64_t lhs;
		std::uint64_t rhs;
		std::uint64_t carry_in;
		std::uint64_t expected_sum;
		std::uint64_t expected_carry;
	};

	const std::array<case_data, 8> cases = {{
		{0ULL, 0ULL, 0ULL, 0ULL, 0ULL},
		{0ULL, 0ULL, 1ULL, 1ULL, 0ULL},
		{std::numeric_limits<std::uint64_t>::max(), 0ULL, 1ULL, 0ULL, 1ULL},
		{std::numeric_limits<std::uint64_t>::max(), 1ULL, 0ULL, 0ULL, 1ULL},
		{std::numeric_limits<std::uint64_t>::max(), std::numeric_limits<std::uint64_t>::max(), 0ULL, std::numeric_limits<std::uint64_t>::max() - 1ULL, 1ULL},
		{std::numeric_limits<std::uint64_t>::max() - 1ULL, 1ULL, 1ULL, 0ULL, 1ULL},
		{0xFFFFFFFF00000000ULL, 0x00000000FFFFFFFFULL, 1ULL, 0ULL, 1ULL},
		{0x8000000000000000ULL, 0x8000000000000000ULL, 0ULL, 0ULL, 1ULL},
	}};

	for (const auto & test_case : cases)
	{
		std::uint64_t carry_out	   = 0;
		const std::uint64_t actual = ccm::_internal::support::add_with_carry<std::uint64_t>(test_case.lhs, test_case.rhs, test_case.carry_in, carry_out);

		EXPECT_EQ(actual, test_case.expected_sum);
		EXPECT_EQ(carry_out, test_case.expected_carry);
	}
}

TEST(CcmathInternalSupportTests, SubWithBorrowUint64MatchesBoundaryCases)
{
	struct case_data
	{
		std::uint64_t lhs;
		std::uint64_t rhs;
		std::uint64_t borrow_in;
		std::uint64_t expected_diff;
		std::uint64_t expected_borrow;
	};

	const std::array<case_data, 8> cases = {{
		{0ULL, 0ULL, 0ULL, 0ULL, 0ULL},
		{0ULL, 0ULL, 1ULL, std::numeric_limits<std::uint64_t>::max(), 1ULL},
		{0ULL, 1ULL, 0ULL, std::numeric_limits<std::uint64_t>::max(), 1ULL},
		{5ULL, 3ULL, 1ULL, 1ULL, 0ULL},
		{std::numeric_limits<std::uint64_t>::max(), std::numeric_limits<std::uint64_t>::max(), 1ULL, std::numeric_limits<std::uint64_t>::max(), 1ULL},
		{0x100000000ULL, 1ULL, 1ULL, 0xFFFFFFFEULL, 0ULL},
		{0x8000000000000000ULL, 0x7FFFFFFFFFFFFFFFULL, 1ULL, 0ULL, 0ULL},
		{0x7FFFFFFFFFFFFFFFULL, 0x8000000000000000ULL, 0ULL, std::numeric_limits<std::uint64_t>::max(), 1ULL},
	}};

	for (const auto & test_case : cases)
	{
		std::uint64_t borrow_out   = 0;
		const std::uint64_t actual = ccm::_internal::support::sub_with_borrow<std::uint64_t>(test_case.lhs, test_case.rhs, test_case.borrow_in, borrow_out);

		EXPECT_EQ(actual, test_case.expected_diff);
		EXPECT_EQ(borrow_out, test_case.expected_borrow);
	}
}

TEST(CcmathInternalSupportTests, MaskHelpersMatchReferenceForAllCounts)
{
	expect_masks_for_all_counts<std::uint8_t>();
	expect_masks_for_all_counts<std::uint16_t>();
	expect_masks_for_all_counts<std::uint32_t>();
	expect_masks_for_all_counts<std::uint64_t>();
}

TEST(CcmathInternalSupportTests, FPBitsMagnitudeAndExponent)
{
	using ccm::_internal::support::fp::FPBits;
	static_assert(FPBits<float>::abs_value(-1.5F) == 1.5F);
	static_assert(FPBits<long double>::abs_value(-1.5L) == 1.5L);
	static_assert(FPBits<long double>{8.0L}.get_exponent() == 3);

	FPBits<long double> extended{-1.5L};
	extended.set_biased_exponent(FPBits<long double>::exponent_bias + 2);
	EXPECT_EQ(extended.get_val(), -6.0L);

	FPBits<double> binary64{1.0};
	binary64.set_biased_exponent(FPBits<double>::exponent_bias - 2);
	EXPECT_EQ(binary64.get_val(), 0.25);
}

TEST(CcmathInternalSupportTests, FPBitsPreserveSignAndFractionAcrossExponents)
{
	using Bits = ccm::_internal::support::fp::FPBits<float>;
	static_assert(!std::is_constructible_v<Bits, double>);
	static_assert(!std::is_constructible_v<Bits, int>);
	static_assert(Bits{-0.0F}.uintval() == 0x80000000U);
	static_assert(Bits{-0.0F}.get_explicit_exponent() == 0);
	static_assert(Bits::max_subnormal().get_explicit_mantissa() == 0x7fffffU);
	static_assert(Bits::min_normal().get_explicit_mantissa() == 0x800000U);

	static_assert(
		[]() constexpr
		{
			Bits x{std::uint32_t{0x80000001U}};

			for (std::uint32_t e = 0; e <= 255; ++e)
			{
				x.set_biased_exponent(e);
				if (x.uintval() != (0x80000001U | (e << 23)) || x.get_explicit_exponent() != (e == 0 ? -126 : static_cast<int>(e) - 127))
				{
					return false;
				}

				if (x.is_normal() != (e > 0 && e < 255) || x.is_finite() != (e < 255) || x.is_signaling_nan() != (e == 255))
				{
					return false;
				}
			}

			return true;
		}());

	using ccm::_internal::types::Sign;
	EXPECT_EQ(Bits::inf(Sign::NEG).uintval(), 0xff800000U);
	EXPECT_EQ(Bits::quiet_nan(Sign::NEG, 1).uintval(), 0xffc00001U);
	EXPECT_EQ(Bits::signaling_nan(Sign::POS, 1).uintval(), 0x7f800001U);
}

TEST(CcmathInternalSupportTests, FPBitsObserversTrackStorageChanges)
{
	using Bits			= ccm::_internal::support::fp::FPBits<double>;
	Bits bits			= Bits::zero();
	const Bits & view	= bits;
	const bool was_zero = view.is_zero();
	bits.set_biased_exponent(Bits::max_biased_exponent);
	const bool became_infinite = !view.is_zero() && view.is_inf();
	bits.set_mantissa(1);
	const bool became_nan = !view.is_inf() && view.is_signaling_nan();

	EXPECT_TRUE(was_zero);
	EXPECT_TRUE(became_infinite);
	EXPECT_TRUE(became_nan);
	EXPECT_EQ(view.uintval(), 0x7ff0000000000001ULL);
}

TEST(CcmathInternalSupportTests, FPBitsRespectX87IntegerBit)
{
	namespace fp			   = ccm::_internal::support::fp;
	using Bits				   = fp::internal::FPRep<fp::FPType::eBinary80>;
	constexpr auto integer_bit = static_cast<Bits::storage_type>(1) << 63;
	constexpr Bits pseudo_denormal{integer_bit};
	static_assert(pseudo_denormal.is_finite() && pseudo_denormal.is_subnormal() && !pseudo_denormal.is_zero());
	static_assert(pseudo_denormal.get_explicit_mantissa() == integer_bit);

	constexpr Bits unnormal{static_cast<Bits::storage_type>(1) << 64};
	static_assert(!unnormal.is_normal() && !unnormal.is_finite() && unnormal.is_signaling_nan());
	static_assert(unnormal.get_explicit_mantissa() == 0);

	constexpr Bits pseudo_infinity{Bits::exponent_mask};
	static_assert(!pseudo_infinity.is_inf() && pseudo_infinity.is_signaling_nan());
	static_assert(Bits{Bits::exponent_mask | integer_bit}.is_inf());
}

TEST(CcmathInternalSupportTests, FloatMultiplyAddAtMidpoints)
{
	using ccm::_internal::support::fused_multiply_add;
	constexpr float x = 1.0F + 0x1p-12F;
	static_assert(fused_multiply_add(x, x, 0x1p-53F) == 0x1.002002p0F);
	static_assert(fused_multiply_add(x, x, -0x1p-53F) == 0x1.002p0F);
	static_assert(fused_multiply_add(-x, x, -0x1p-53F) == -0x1.002002p0F);
	static_assert(fused_multiply_add(x, x, 0.0F) == 0x1.002p0F);
	static_assert(fused_multiply_add(0x1p-126F, 0.5F, 0.0F) == 0x1p-127F);
	static_assert(fused_multiply_add(1.0F, 2.0F, -2.0F) == 0.0F);
	SUCCEED();
}

TEST(CcmathInternalSupportTests, PolynomialAndSelectionAcrossLanes)
{
	namespace simd = ccm::_internal::simd;
#ifdef CCM_CONFIG_DISABLE_RUNTIME_SIMD
	static_assert(simd::NativePack<float>::lanes == 1);
	static_assert(simd::NativePack<double>::lanes == 1);
#endif
#if defined(CCMATH_HAS_SCALAR_SSE2) || defined(CCMATH_HAS_SCALAR_NEON64)
	static_assert(ccm::_internal::rt::ScalarMath<float>::available);
	static_assert(ccm::_internal::rt::ScalarMath<double>::available);
#endif
	check_math_pack<simd::Pack<simd::Scalar<float>>>();
	check_math_pack<simd::Pack<simd::Scalar<double>>>();
	check_math_pack<simd::NativePack<float>>();
	check_math_pack<simd::NativePack<double>>();
}

TEST(CcmathInternalSupportTests, PolynomialHornerOrder)
{
	using ccm::_internal::support::polyeval;
	static_assert(polyeval(2.0, 3.0) == 3.0);
	static_assert(polyeval(2.0F, 3.0F, 5.0F) == 13.0F);
	static_assert(polyeval(2.0, 3.0, 5.0, 7.0) == 41.0);
	static_assert(polyeval(2.0L, 3.0L, 5.0L, 7.0L, 11.0L) == 129.0L);
	static_assert(polyeval(2.0, 3.0, 5.0, 7.0, 11.0, 13.0) == 337.0);

	using ccm::_internal::types::DoubleDouble;
	constexpr DoubleDouble one{1.0, 0.0};
	constexpr auto sum = polyeval(DoubleDouble{0.5, 0.0}, one, one, one, one, one, one);
	static_assert(sum.hi == 1.96875 && sum.lo == 0.0);
	SUCCEED();
}

#ifdef CCMATH_USE_FUSED_MULTIPLY_ADD
TEST(CcmathInternalSupportTests, MultiplyAddPreservesProductResidual)
{
	volatile double x = 1.0 + 0x1p-27;
	volatile double y = 1.0 - 0x1p-27;
	EXPECT_EQ(ccm::_internal::support::multiply_add(x, y, -1.0), -0x1p-54);
	EXPECT_EQ(ccm::_internal::support::polyeval(x, -1.0, y, 0.0), -0x1p-54);

	volatile float xf = 1.0F + 0x1p-13F;
	volatile float yf = 1.0F - 0x1p-13F;
	EXPECT_EQ(ccm::_internal::support::multiply_add(xf, yf, -1.0F), -0x1p-26F);
}
#endif

TEST(CcmathInternalSupportTests, FastTwoSumProducesKnownResiduals)
{
	double hi = 0.0;
	double lo = 0.0;

	volatile double low = 0x1p-54;
	ccm::_internal::support::fast_two_sum(hi, lo, 1.0, low);
	EXPECT_DOUBLE_EQ(hi, 1.0);
	EXPECT_DOUBLE_EQ(lo, 0x1p-54);

	ccm::_internal::support::fast_two_sum(hi, lo, -1.0, -0x1p-54);
	EXPECT_DOUBLE_EQ(hi, -1.0);
	EXPECT_DOUBLE_EQ(lo, -0x1p-54);

	ccm::_internal::support::fast_two_sum(hi, lo, 0x1.fffffffffffffp+52, 1.0);
	EXPECT_DOUBLE_EQ(hi, 0x1p+53);
	EXPECT_DOUBLE_EQ(lo, 0.0);
}

TEST(CcmathInternalSupportTests, TwoSumProducesKnownResiduals)
{
	double sum = 0.0;
	double err = 0.0;

	volatile double low = 0x1p-54;
	ccm::_internal::support::two_sum(sum, err, low, 1.0);
	EXPECT_DOUBLE_EQ(sum, 1.0);
	EXPECT_DOUBLE_EQ(err, 0x1p-54);

	ccm::_internal::support::two_sum(sum, err, -0x1p-54, -1.0);
	EXPECT_DOUBLE_EQ(sum, -1.0);
	EXPECT_DOUBLE_EQ(err, -0x1p-54);

	ccm::_internal::support::two_sum(sum, err, 0x1.fffffffffffffp+52, 1.0);
	EXPECT_DOUBLE_EQ(sum, 0x1p+53);
	EXPECT_DOUBLE_EQ(err, 0.0);
}

TEST(CcmathInternalSupportTests, VeltkampSplitReconstructsInput)
{
	long double xh = 0.0L;
	long double xl = 0.0L;

	for (long double input : {0.0L, 1.0L, -1.0L, 0x1.12345678p+40L, -0x1.98765432p-20L, 0x1.ffffffffp+12L})
	{
		ccm::_internal::support::veltkamp_split(xh, xl, input);
		EXPECT_EQ(xh + xl, input);
		EXPECT_LE(std::abs(xl), std::abs(input) + 1.0L);
	}
}

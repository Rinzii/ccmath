/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "ccmath/__internal/support/bit_cast.hpp"
#include "ccmath/__internal/support/fp/fp_bits.hpp"

#include <gtest/gtest.h>

#include <cstdint> // IWYU pragma: keep

namespace
{
	namespace builtin = ccm::_internal::builtin;
	namespace support = ccm::_internal::support;

	struct Incomplete;

	union Number
	{
		float value;
		std::uint32_t bits;
	};

	struct NonTrivial
	{
		float value;

		~NonTrivial() {}
	};

	static_assert(builtin::has_constexpr_bit_cast<std::uint32_t, float>);
	static_assert(builtin::has_runtime_bit_cast<float, std::uint32_t>);
	static_assert(!builtin::has_constexpr_bit_cast<std::uint32_t, double>);
	static_assert(!builtin::has_runtime_bit_cast<NonTrivial, float>);
	static_assert(!builtin::has_runtime_bit_cast<float, NonTrivial>);
	static_assert(!builtin::has_runtime_bit_cast<Incomplete, Incomplete>);
	static_assert(!builtin::has_runtime_bit_cast<void, void>);
	static_assert(!builtin::has_runtime_bit_cast<unsigned char[sizeof(float)], float>);
	static_assert(builtin::has_runtime_bit_cast<float, unsigned char[sizeof(float)]>);
	static_assert(builtin::has_runtime_bit_cast<Number, float>);
	static_assert(!builtin::has_constexpr_bit_cast<Number, float>);
	static_assert(!builtin::has_constexpr_bit_cast<volatile std::uint32_t, float>);
	static_assert(!builtin::has_constexpr_bit_cast<std::uint32_t, volatile float>);
	static_assert(builtin::has_runtime_bit_cast<std::uintptr_t, int *>);
	static_assert(!builtin::has_constexpr_bit_cast<std::uintptr_t, int *>);
	static_assert(!builtin::has_constexpr_bit_cast<decltype(&Number::bits), decltype(&Number::bits)>);

	static_assert(builtin::bit_cast_ct<std::uint32_t>(-0.0F) == 0x80000000U);
	static_assert(support::bit_cast<double>(std::uint64_t{0x3FF0000000000000ULL}) == 1.0);

	using LongBits = support::fp::FPBits<long double>;
	using Storage  = LongBits::storage_type;
	static_assert(sizeof(Storage) == sizeof(long double));
	static_assert(support::bit_cast<Storage>(-0.0L) == LongBits::sign_mask);
	static_assert((support::bit_cast<Storage>(1.0L) & LongBits::exponent_mask) ==
				  (static_cast<Storage>(LongBits::exponent_bias) << LongBits::significand_length));
	static_assert(support::bit_cast<long double>(support::bit_cast<Storage>(-1.5L)) == -1.5L);
	static_assert(support::bit_cast<long double>(LongBits::sign_mask) == 0.0L);
} // namespace

TEST(CcmathBitCast, RuntimeRoundTrip)
{
	int number		   = 42;
	const auto address = support::bit_cast<std::uintptr_t>(&number);
	EXPECT_EQ(support::bit_cast<int *>(address), &number);

	volatile float negative_zero = -0.0F;
	EXPECT_EQ(builtin::bit_cast_rt<std::uint32_t>(static_cast<float>(negative_zero)), 0x80000000U);

	volatile long double value = -1.5L;
	const auto storage		   = support::bit_cast<Storage>(static_cast<long double>(value));
	EXPECT_EQ(support::bit_cast<long double>(storage), -1.5L);
}

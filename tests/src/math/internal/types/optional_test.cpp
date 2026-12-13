/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "ccmath/__internal/types/optional.hpp"
#include "ccmath/__internal/types/sign.hpp"

#include <gtest/gtest.h>

#include <type_traits>

using ccm::_internal::types::Optional;
using ccm::_internal::types::Sign;

TEST(CcmathInternalTypesTests, OptionalDistinguishesZeroFromEmpty)
{
	constexpr Optional<int> zero{0};
	static_assert(zero.has_value() && *zero == 0);
	static_assert(zero.value_or(7) == 0);

	constexpr Optional<int> empty;
	static_assert(!empty);
	static_assert(empty.value_or(7) == 7);
}

TEST(CcmathInternalTypesTests, OptionalCopiesTheActiveMember)
{
	static_assert(std::is_trivially_copyable_v<Optional<Sign>>);
	const Optional<Sign> negative{Sign::NEG};
	Optional<Sign> sign;
	sign = negative;
	ASSERT_TRUE(sign.has_value());
	EXPECT_TRUE((*sign).is_neg());

	*sign = Sign::POS;
	EXPECT_TRUE((*sign).is_pos());
	EXPECT_TRUE((*negative).is_neg());

	sign = {};
	EXPECT_FALSE(sign.has_value());
}

/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include <gtest/gtest.h>

#include <ccmath/ext/is_power_of_two.hpp>

#include <limits>
#include <type_traits>

namespace
{
	template <typename T, typename = void>
	struct IsPowerOfTwoAccepts : std::false_type
	{};

	template <typename T>
	struct IsPowerOfTwoAccepts<T, std::void_t<decltype(ccm::ext::is_power_of_two(T{}))>> : std::true_type
	{};
} // namespace

TEST(CcmathExtIsPowerOfTwoTest, AcceptsIntegersExceptBool)
{
	static_assert(IsPowerOfTwoAccepts<int>::value);
	static_assert(!IsPowerOfTwoAccepts<double>::value);
	static_assert(!IsPowerOfTwoAccepts<bool>::value);

	static_assert(ccm::ext::is_power_of_two(static_cast<unsigned char>(128)));
	static_assert(!ccm::ext::is_power_of_two(static_cast<signed char>(-8)));
	static_assert(ccm::ext::ispow2(static_cast<char16_t>(32)));
}

TEST(CcmathExtIsPowerOfTwoTest, Smoke)
{
	static_assert(ccm::ext::is_power_of_two(1U));
	static_assert(ccm::ext::is_power_of_two(8U));
	static_assert(!ccm::ext::is_power_of_two(0U));
	static_assert(!ccm::ext::is_power_of_two(6U));
	static_assert(ccm::ext::is_power_of_two(4));
	static_assert(!ccm::ext::is_power_of_two(-4));
	static_assert(!ccm::ext::is_power_of_two(std::numeric_limits<int>::min()));
	static_assert(ccm::ext::ispow2(16));
	static_assert(ccm::ext::ispow2(32));

	EXPECT_TRUE(ccm::ext::is_power_of_two(16U));
	EXPECT_FALSE(ccm::ext::is_power_of_two(15U));
	EXPECT_TRUE(ccm::ext::ispow2(64U));
	EXPECT_FALSE(ccm::ext::is_power_of_two(std::numeric_limits<int>::min()));
}

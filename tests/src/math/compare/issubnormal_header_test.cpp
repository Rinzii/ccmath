/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

// The public header comes first so that it must compile on its own.
#include "ccmath/math/compare/issubnormal.hpp"

#include <gtest/gtest.h>

#include <limits>
#include <type_traits>
#include <utility>

namespace
{
	template <typename T, typename = void>
	struct accepts : std::false_type
	{};

	template <typename T>
	struct accepts<T, std::void_t<decltype((ccm::issubnormal)(std::declval<const T &>()))>> : std::true_type
	{};

	// The floating-point overloads take the caller's object by reference, return bool and do not throw.
	constexpr bool (*float_overload)(const float &) noexcept   = &ccm::issubnormal;
	constexpr bool (*double_overload)(const double &) noexcept = &ccm::issubnormal;

	static_assert(std::is_same_v<decltype((ccm::issubnormal)(std::declval<const float &>())), bool>);
	static_assert(std::is_same_v<decltype((ccm::issubnormal)(std::declval<const double &>())), bool>);
	static_assert(std::is_same_v<decltype((ccm::issubnormal)(0)), bool>);
	static_assert(std::is_same_v<decltype((ccm::issubnormal)(0U)), bool>);
	static_assert(std::is_same_v<decltype((ccm::issubnormal)(0LL)), bool>);
	static_assert(noexcept((ccm::issubnormal)(0.0F)));
	static_assert(noexcept((ccm::issubnormal)(0.0)));
	static_assert(noexcept((ccm::issubnormal)(0)));

	// A float argument selects the float overload, so it is classified as a float and not widened first.
	static_assert(float_overload(std::numeric_limits<float>::denorm_min()));
	static_assert((ccm::issubnormal)(std::numeric_limits<float>::denorm_min()));
	static_assert(double_overload(std::numeric_limits<double>::denorm_min()));
	static_assert(!(ccm::issubnormal)(static_cast<double>(std::numeric_limits<float>::denorm_min())));

	static_assert(accepts<float>::value);
	static_assert(accepts<double>::value);
	static_assert(accepts<int>::value);
	static_assert(accepts<unsigned long long>::value);
	// long double is tracked in issue #423. Until then it matches neither overload better than the other.
	static_assert(!accepts<long double>::value);
} // namespace

TEST(CcmathCompareTests, IsSubnormalStandaloneHeader)
{
#ifndef issubnormal
	// Without a macro in scope the usual call syntax works as well.
	static_assert(ccm::issubnormal(std::numeric_limits<float>::denorm_min()));
	static_assert(!ccm::issubnormal(std::numeric_limits<double>::min()));
	static_assert(!ccm::issubnormal(1));
#endif

	// Each value is loaded as its own type, so no conversion can raise a flag in this test.
	const volatile float float_sink	  = std::numeric_limits<float>::denorm_min();
	const volatile double double_sink = std::numeric_limits<double>::min();
	const float narrow				  = float_sink;
	const double wide				  = double_sink;
	EXPECT_TRUE(float_overload(narrow));
	EXPECT_FALSE(double_overload(wide));
}

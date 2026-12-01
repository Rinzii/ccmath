/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "ccmath/__internal/config/long_double_format.hpp"
#include "ccmath/__internal/config/type_support.hpp"

#include <gtest/gtest.h>

#include <limits>
#include <string_view>

namespace
{
	void ExpectMacroMatchesFormat(ccm::_internal::config::LongDoubleFormat expected)
	{
		EXPECT_EQ(ccm::_internal::config::detect_long_double_format(), expected);
		EXPECT_STREQ(ccm::_internal::config::long_double_format_name(expected),
					 ccm::_internal::config::long_double_format_name(ccm::_internal::config::detect_long_double_format()));
	}
} // namespace

TEST(PowlFormatDetection, NumericLimitsMatchExpectedTier)
{
	const int digits	   = std::numeric_limits<long double>::digits;
	const int max_exponent = std::numeric_limits<long double>::max_exponent;

	std::cout << "long double format: digits=" << digits << " max_exponent=" << max_exponent
			  << " name=" << ccm::_internal::config::long_double_format_name(ccm::_internal::config::detect_long_double_format()) << '\n';

	EXPECT_GT(digits, 0);
	EXPECT_GT(max_exponent, 0);

#if defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT64)
	EXPECT_EQ(digits, 53);
	EXPECT_EQ(max_exponent, 1024);
	ExpectMacroMatchesFormat(ccm::_internal::config::LongDoubleFormat::eDouble);
#elif defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT80)
	EXPECT_EQ(digits, 64);
	EXPECT_EQ(max_exponent, 16384);
	ExpectMacroMatchesFormat(ccm::_internal::config::LongDoubleFormat::eX87Extended);
#elif defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT128)
	EXPECT_EQ(digits, 113);
	EXPECT_EQ(max_exponent, 16384);
	ExpectMacroMatchesFormat(ccm::_internal::config::LongDoubleFormat::eIEEEBinary128);
#else
	ExpectMacroMatchesFormat(ccm::_internal::config::LongDoubleFormat::eUnknown);
#endif
}

TEST(PowlFormatDetection, StableFormatNameIsNonEmpty)
{
	const char * name = ccm::_internal::config::long_double_format_name(ccm::_internal::config::detect_long_double_format());
	ASSERT_NE(name, nullptr);
	EXPECT_GT(std::string_view{name}.size(), 0u);
}

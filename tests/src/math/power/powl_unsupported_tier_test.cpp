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
#include "ccmath/__internal/config/powl_policy.hpp"
#include "ccmath/ccmath.hpp"
#include "ccmath/math/power/__pow/kernel.hpp"
#include "oracle/powl_path_reporting.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <iostream>
#include <limits>

// Call detect_long_double_format() directly in the condition rather than binding it to a const
// local. A const local initialized from a constexpr function reads as a compile-time constant to
// MSVC /W4 (C4127), while if constexpr here would make the post-skip body unreachable (C4702).
#define REQUIRE_BINARY128_OR_UNKNOWN()                                                                                                                         \
	do                                                                                                                                                         \
	{                                                                                                                                                          \
		if (ccm::_internal::config::detect_long_double_format() != ccm::_internal::config::LongDoubleFormat::eIEEEBinary128 &&                                 \
			ccm::_internal::config::detect_long_double_format() != ccm::_internal::config::LongDoubleFormat::eUnknown)                                         \
		{                                                                                                                                                      \
			GTEST_SKIP() << "binary128 or unknown long double required";                                                                                       \
		}                                                                                                                                                      \
	} while (false)

TEST(PowlExtendedPolicy, DetectsBinary128OrUnknown)
{
	REQUIRE_BINARY128_OR_UNKNOWN();
	const auto format = ccm::_internal::config::detect_long_double_format();

	std::cout << "powl precision policy format=" << ccm::_internal::config::long_double_format_name(format)
			  << " fallback=" << (ccm::_internal::config::reduced_precision_powl_fallback_enabled() ? "enabled" : "disabled") << '\n';
	EXPECT_TRUE(format == ccm::_internal::config::LongDoubleFormat::eIEEEBinary128 || format == ccm::_internal::config::LongDoubleFormat::eUnknown);
}

TEST(PowlExtendedPolicy, UsesNativePrecisionOrExplicitFallback)
{
	REQUIRE_BINARY128_OR_UNKNOWN();

	const long double base	   = 2.0L;
	const long double exponent = 3.0L;
	const auto path			   = ccm::test::oracle::classify_powl_gen_path(base, exponent);

#ifdef CCM_TYPES_LONG_DOUBLE_IS_FLOAT128
	EXPECT_EQ(path, ccm::test::oracle::PowlImplementationPath::Ld128Native);
	EXPECT_FALSE(ccm::test::oracle::powl_path_is_reduced_precision(path));
	EXPECT_EQ(ccm::_internal::gen::pow_gen(base, exponent), 8.0L);
	constexpr long double adjacent = 0x1.0000000000000000000000000001p0L;
	static_assert(ccm::_internal::gen::pow_gen(adjacent, 1.0L) == adjacent);
	static_assert(ccm::_internal::gen::pow_gen(2.0L, -16494.0L) == std::numeric_limits<long double>::denorm_min());
	EXPECT_EQ(ccm::_internal::gen::pow_gen(0x1p-10000L, -1.0L), 0x1p10000L);
	EXPECT_EQ(ccm::_internal::gen::pow_gen(-1.0L, 0x1.0000000000000000000000000001p112L), -1.0L);
	EXPECT_EQ(ccm::_internal::gen::pow_gen(81.0L, 0.25L), 3.0L);
#else
	if (ccm::_internal::config::reduced_precision_powl_fallback_enabled())
	{
		EXPECT_TRUE(path == ccm::test::oracle::PowlImplementationPath::UnknownReducedPrecisionFallback);
		EXPECT_TRUE(ccm::test::oracle::powl_path_is_reduced_precision(path));
		const long double actual   = ccm::_internal::gen::pow_gen(base, exponent);
		const long double expected = static_cast<long double>(ccm::_internal::gen::pow_gen(static_cast<double>(base), static_cast<double>(exponent)));
		EXPECT_EQ(actual, expected);
	}
	else
	{
		EXPECT_TRUE(path == ccm::test::oracle::PowlImplementationPath::UnknownUnsupported);
		EXPECT_TRUE(std::isnan(ccm::_internal::gen::pow_gen(base, exponent)));
	}
#endif
}

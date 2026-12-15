/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#pragma once

#include "utils/helpers.hpp"

#include <gtest/gtest.h>

#include <ccmath/__internal/predef/has_builtin.hpp>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint> // IWYU pragma: keep
#include <ios>
#include <type_traits>

#if (CCM_HAS_BUILTIN(__builtin_FILE) && CCM_HAS_BUILTIN(__builtin_LINE)) || (defined(_MSC_VER) && !defined(__clang__) && _MSC_VER >= 1927)
	#define CCM_TEST_CALLER const char *caller_file = __builtin_FILE(), int caller_line = __builtin_LINE()
#else
	#define CCM_TEST_CALLER const char *caller_file = "", int caller_line = 0
#endif
#define CCM_TEST_TRACE_CALLER " caller=" << caller_file << ':' << caller_line

namespace ccm::test
{
	// Informal policy: stay within 4 ULP of the standard-library result. Document known exceptions
	// with a TODO in the implementation plus a regression test.
	inline constexpr std::int64_t kMaxAllowedUlp = 4;

	template <typename T>
	constexpr const char * ComparisonType()
	{
		return std::is_same_v<T, double> ? "double" : std::is_same_v<T, float> ? "float" : std::is_same_v<T, long double> ? "long_double" : "other";
	}

	template <typename T>
	::testing::Message UnaryComparisonTrace(T input, const char * caller_file, int caller_line)
	{
		return ::testing::Message() << "unary=" << ComparisonType<T>() << " input=" << std::hexfloat << input << CCM_TEST_TRACE_CALLER;
	}

	template <typename T>
	void ExpectSameFloatingAsStd(T actual, T expected, std::int64_t max_ulp = kMaxAllowedUlp, CCM_TEST_CALLER)
	{
		static_assert(std::is_floating_point_v<T>, "T must be floating-point");
		SCOPED_TRACE(::testing::Message() << "comparison=" << ComparisonType<T>() << CCM_TEST_TRACE_CALLER);

		if (std::isnan(expected))
		{
			EXPECT_TRUE(std::isnan(actual)) << "expected NaN result";
			return;
		}

		if (std::isinf(expected))
		{
			EXPECT_EQ(actual, expected);
			return;
		}

		if (actual == T{} && expected == T{})
		{
			EXPECT_EQ(std::signbit(actual), std::signbit(expected)) << "signed-zero mismatch";
			return;
		}

		EXPECT_LE(ulp_difference(actual, expected), max_ulp) << "actual=" << actual << " expected=" << expected;
	}

	template <typename T>
	void ExpectUlpNearVsStd(T actual, T expected, std::int64_t max_ulp = kMaxAllowedUlp)
	{
		ExpectSameFloatingAsStd(actual, expected, max_ulp);
	}

	template <typename T, typename CcmFn, typename StdFn>
	void ExpectUlpUnaryVsStd(T input, CcmFn ccm_fn, StdFn std_fn, std::int64_t max_ulp = kMaxAllowedUlp, CCM_TEST_CALLER)
	{
		SCOPED_TRACE(UnaryComparisonTrace(input, caller_file, caller_line));
		ExpectSameFloatingAsStd(ccm_fn(input), std_fn(input), max_ulp);
	}

	template <typename T, typename CcmFn, typename StdFn>
	void ExpectUlpBinaryVsStd(T x, T y, CcmFn ccm_fn, StdFn std_fn, std::int64_t max_ulp = kMaxAllowedUlp)
	{
		ExpectSameFloatingAsStd(ccm_fn(x, y), std_fn(x, y), max_ulp);
	}

	template <typename T, typename CcmFn, typename StdFn, std::size_t N>
	void ExpectUlpUnaryOver(const T (&inputs)[N], CcmFn ccm_fn, StdFn std_fn, std::int64_t max_ulp = kMaxAllowedUlp)
	{
		for (T input : inputs)
		{
			SCOPED_TRACE(input);
			ExpectUlpUnaryVsStd(input, ccm_fn, std_fn, max_ulp);
		}
	}

	template <typename T, typename CcmFn, typename StdFn, std::size_t N>
	void ExpectUlpUnaryOver(const std::array<T, N> & inputs, CcmFn ccm_fn, StdFn std_fn, std::int64_t max_ulp = kMaxAllowedUlp)
	{
		for (T input : inputs)
		{
			SCOPED_TRACE(input);
			ExpectUlpUnaryVsStd(input, ccm_fn, std_fn, max_ulp);
		}
	}

	template <typename T, typename CcmFn, typename StdFn>
	void ExpectDomainEdgeMatchesStd(T input, CcmFn ccm_fn, StdFn std_fn)
	{
		SCOPED_TRACE(input);
		ExpectSameFloatingAsStd(ccm_fn(input), std_fn(input), kMaxAllowedUlp);
	}

	template <typename T, typename CcmFn>
	void ExpectCcmNegativeDomainNaN(T input, CcmFn ccm_fn)
	{
		SCOPED_TRACE(input);
		const T result = ccm_fn(input);
		EXPECT_TRUE(std::isnan(result));
		EXPECT_TRUE(std::signbit(result));
	}

	template <typename T, typename CcmFn, typename StdFn>
	bool IsLikelyUnimplementedStub(T probe, CcmFn ccm_fn, StdFn std_fn)
	{
		return ccm_fn(probe) == T{} && std_fn(probe) != T{};
	}

} // namespace ccm::test

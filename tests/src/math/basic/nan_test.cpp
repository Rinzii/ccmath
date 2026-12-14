/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "ccmath/__internal/support/fp/fp_bits.hpp"
#include "ccmath/math/basic/nan.hpp"
#include "ccmath/math/compare/isnan.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <initializer_list>

namespace
{
	using ccm::_internal::support::fp::FPBits;
}

TEST(CcmathBasicTests, NanStaticAssert)
{
	// Assume we have access to ccm::isnan
	static_assert(ccm::isnan(ccm::nanf("")), "ccm::nanf() is NOT static assertable!");
	static_assert(ccm::isnan(ccm::nan("")), "ccm::nan() is NOT static assertable!");
	static_assert(ccm::isnan(ccm::nanl("")), "ccm::nanl() is NOT static assertable!");
	static_assert(ccm::isnan(ccm::nanl("0x42")));
}

TEST(CcmathBasicTests, NanPayloads)
{
	struct NanCase
	{
		const char * tag;
		unsigned payload;
	};

	constexpr NanCase cases[] = {{"", 0},
								 {"1", 1},
								 {"2", 2},
								 {"a", 0},
								 {"foobar", 0},
								 {"foo123bar", 0},
								 {"0x1", 1},
								 {"0x2", 2},
								 {"000000000000000000000000000000000000000000000000000000001", 1},
								 {"000000000000000000000000000000000000000000000000000000002", 2}};

	for (const auto & sample : cases)
	{
		SCOPED_TRACE(sample.tag);
#if defined(_MSC_VER)
		constexpr unsigned payload = 0;
#else
		const unsigned payload = sample.payload;
#endif
		constexpr auto sign = ccm::_internal::types::Sign::POS;
		EXPECT_EQ(FPBits<double>(ccm::nan(sample.tag)), FPBits<double>::quiet_nan(sign, payload));

// 64-bit long double nanl tests trigger an SEH fault on Intel DPC++. Disabled until investigated.
#if !(defined(SYCL_LANGUAGE_VERSION) || defined(__INTEL_LLVM_COMPILER))
		EXPECT_EQ(FPBits<long double>(ccm::nanl(sample.tag)), FPBits<long double>::quiet_nan(sign, payload));
#endif
	}
}

TEST(CcmathBasicTests, NanPayloadSyntax)
{
	for (const char * tag : {"", "0x", "0X", "0x2G", "0xQ1", "1a", "42!"})
	{
		SCOPED_TRACE(tag);
		EXPECT_EQ(FPBits<float>(ccm::nanf(tag)), FPBits<float>(ccm::nanf("")));
		EXPECT_EQ(FPBits<double>(ccm::nan(tag)), FPBits<double>(ccm::nan("")));
#if !(defined(SYCL_LANGUAGE_VERSION) || defined(__INTEL_LLVM_COMPILER))
		EXPECT_EQ(FPBits<long double>(ccm::nanl(tag)), FPBits<long double>(ccm::nanl("")));
#endif
	}

	static_assert(FPBits<float>(ccm::nanf("42")) == FPBits<float>(ccm::nanf("0X2A")));
	static_assert(FPBits<double>(ccm::nan("42")) == FPBits<double>(ccm::nan("0x2a")));
	static_assert(FPBits<long double>(ccm::nanl("42")) == FPBits<long double>(ccm::nanl("0x2a")));
}

TEST(CcmathBasicTests, NanPayloadKeepsLowBits)
{
#if defined(_MSC_VER)
	EXPECT_EQ(FPBits<double>(ccm::nan("42")), FPBits<double>(ccm::nan("")));
#else
	static_assert(FPBits<float>(ccm::nanf("0x12345678")).uintval() == 0x7ff45678U);
	static_assert(FPBits<double>(ccm::nan("0x7FF8000000000000")).uintval() == 0x7ff8000000000000ULL);
	static_assert(FPBits<double>(ccm::nan("0x7FF8000000000001")).uintval() == 0x7ff8000000000001ULL);

	for (const char * tag : {"9223372036854775809", "0x100000000000000000000000000000001"})
	{
		SCOPED_TRACE(tag);
		EXPECT_EQ(FPBits<float>(ccm::nanf(tag)), FPBits<float>(ccm::nanf("1")));
		EXPECT_EQ(FPBits<double>(ccm::nan(tag)), FPBits<double>(ccm::nan("1")));
	}
#endif
}

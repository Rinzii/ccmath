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

#ifdef CCM_CONFIG_DETERMINISTIC
	#include "ccmath/ccmath.hpp"
	#include "utils/fenv_fixture.hpp"
	#include "utils/test_runtime.hpp"
#endif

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
#if defined(_MSC_VER) && !defined(CCM_CONFIG_DETERMINISTIC)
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
#if defined(_MSC_VER) && !defined(CCM_CONFIG_DETERMINISTIC)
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

#ifdef CCM_CONFIG_DETERMINISTIC
TEST(CcmathBasicTests, DeterministicInvalidResults)
{
	const ccm::test::ScopedFenvEnvironment environment;
	const auto check = [](auto one)
	{
		using Bits			= FPBits<decltype(one)>;
		const auto zero		= ccm::test::runtime_value(one - one);
		const auto inf		= ccm::test::runtime_value(Bits::inf().get_val());
		const auto negative = ccm::test::runtime_value(-one);

		constexpr auto expected	 = Bits::quiet_nan().uintval();
		constexpr auto log_error = Bits::quiet_nan(ccm::_internal::types::Sign::NEG).uintval();

		EXPECT_EQ(Bits{ccm::log(negative)}.uintval(), log_error);
		EXPECT_EQ(Bits{ccm::log10(negative)}.uintval(), log_error);
		EXPECT_EQ(Bits{ccm::log1p(negative - one)}.uintval(), log_error);
		EXPECT_EQ(Bits{ccm::log2(negative)}.uintval(), log_error);
		EXPECT_EQ(Bits{ccm::sqrt(negative)}.uintval(), expected);
		EXPECT_EQ(Bits{ccm::fma(inf, zero, one)}.uintval(), expected);
		EXPECT_EQ(Bits{ccm::fma(inf, one, -inf)}.uintval(), expected);
		EXPECT_EQ(Bits{ccm::lerp(zero, inf, zero)}.uintval(), expected);
		EXPECT_EQ(Bits{ccm::fmod(inf, one)}.uintval(), expected);
		EXPECT_EQ(Bits{ccm::remainder(one, zero)}.uintval(), expected);

		int quotient = 17;
		EXPECT_EQ(Bits{ccm::remquo(inf, one, &quotient)}.uintval(), expected);
		EXPECT_EQ(quotient, 0);
	};

	check(1.0F);
	check(1.0);
}

TEST(CcmathBasicTests, DeterministicNanPropagation)
{
	const ccm::test::ScopedFenvEnvironment environment;
	const auto check = [](auto one)
	{
		using Bits = FPBits<decltype(one)>;
		using ccm::_internal::types::Sign;
		const auto first	 = Bits::quiet_nan(Sign::NEG, 0x12345);
		const auto second	 = Bits::quiet_nan(Sign::POS, 0x54321);
		const auto x		 = ccm::test::runtime_value(first.get_val());
		const auto y		 = ccm::test::runtime_value(second.get_val());
		const auto signaling = ccm::test::runtime_value(Bits::signaling_nan(Sign::NEG, 0x12345).get_val());
		const auto inf		 = ccm::test::runtime_value(Bits::inf().get_val());

		EXPECT_EQ(Bits{ccm::sqrt(ccm::test::runtime_value(-one))}.uintval(), Bits::quiet_nan().uintval());
		EXPECT_EQ(Bits{ccm::log(ccm::test::runtime_value(-one))}.uintval(), Bits::quiet_nan(Sign::NEG).uintval());
		EXPECT_EQ(Bits{ccm::log2(ccm::test::runtime_value(-one))}.uintval(), Bits::quiet_nan(Sign::NEG).uintval());
		EXPECT_EQ(Bits{ccm::log10(ccm::test::runtime_value(-one))}.uintval(), Bits::quiet_nan(Sign::NEG).uintval());
		EXPECT_EQ(Bits{ccm::sqrt(signaling)}.uintval(), first.uintval());
		EXPECT_EQ(Bits{ccm::log2(signaling)}.uintval(), first.uintval());
		EXPECT_EQ(Bits{ccm::logb(signaling)}.uintval(), first.uintval());
		EXPECT_EQ(Bits{ccm::acos(signaling)}.uintval(), first.uintval());
		EXPECT_EQ(Bits{ccm::asin(signaling)}.uintval(), first.uintval());
		EXPECT_EQ(Bits{ccm::fma(x, y, signaling)}.uintval(), first.uintval());
		EXPECT_EQ(Bits{ccm::fma(one, y, x)}.uintval(), second.uintval());
		EXPECT_EQ(Bits{ccm::fma(inf, one - one, x)}.uintval(), first.uintval());
		EXPECT_EQ(Bits{ccm::lerp(x, y, signaling)}.uintval(), first.uintval());
		EXPECT_EQ(Bits{ccm::fdim(x, signaling)}.uintval(), first.uintval());
		EXPECT_EQ(Bits{ccm::fmax(x, y)}.uintval(), first.uintval());
		EXPECT_EQ(Bits{ccm::fmin(y, x)}.uintval(), second.uintval());
		EXPECT_EQ(ccm::fmin(one, x), one);
		EXPECT_EQ(ccm::fmax(y, one), one);
		EXPECT_EQ(Bits{ccm::fmod(y, signaling)}.uintval(), second.uintval());
		EXPECT_EQ(Bits{ccm::remainder(y, signaling)}.uintval(), second.uintval());
		EXPECT_EQ(Bits{ccm::nextafter(y, signaling)}.uintval(), second.uintval());
		EXPECT_EQ(Bits{ccm::hypot(y, signaling)}.uintval(), second.uintval());
		EXPECT_EQ(Bits{ccm::hypot(one, y, signaling)}.uintval(), second.uintval());
		EXPECT_EQ(ccm::hypot(inf, x), inf);
		EXPECT_EQ(Bits{ccm::atan2(y, signaling)}.uintval(), second.uintval());
		EXPECT_EQ(Bits{ccm::atan2(signaling, y)}.uintval(), first.uintval());

		int quotient = 17;
		EXPECT_EQ(Bits{ccm::remquo(y, signaling, &quotient)}.uintval(), second.uintval());
		EXPECT_EQ(quotient, 0);
		EXPECT_EQ(ccm::remquo(-13 * one, one, &quotient), one - one);
		EXPECT_EQ(quotient, -5);

		int exponent = 17;
		EXPECT_EQ(Bits{ccm::frexp(x, &exponent)}.uintval(), first.uintval());
		EXPECT_EQ(exponent, 0);

		exponent = 17;
		EXPECT_EQ(Bits{ccm::frexp(signaling, exponent)}.uintval(), first.uintval());
		EXPECT_EQ(exponent, 0);

		exponent = 17;
		EXPECT_EQ(ccm::frexp(inf, exponent), inf);
		EXPECT_EQ(exponent, 0);

		using Wide			   = FPBits<long double>;
		constexpr auto payload = static_cast<typename Wide::storage_type>(0x12345) << (Wide::fraction_length - Bits::fraction_length);
		const auto target	   = ccm::test::runtime_value(Wide::quiet_nan(Sign::NEG, payload).get_val());
		EXPECT_EQ(Bits{ccm::nexttoward(one, target)}.uintval(), first.uintval());
		EXPECT_EQ(Bits{ccm::nexttoward(y, target)}.uintval(), second.uintval());
	};

	check(1.0F);
	check(1.0);
}

TEST(CcmathBasicTests, DeterministicNanPayloadBeforeConversion)
{
	const ccm::test::ScopedFenvEnvironment environment;
	const auto check = [](auto one)
	{
		using Bits		= FPBits<decltype(one)>;
		const auto nan	= Bits::quiet_nan(ccm::_internal::types::Sign::NEG, 0x12345);
		const auto x	= ccm::test::runtime_value(nan.get_val());
		const auto half = one / 2;

		EXPECT_EQ(Bits{ccm::exp(x)}.uintval(), nan.uintval());
		EXPECT_EQ(Bits{ccm::exp2(x)}.uintval(), nan.uintval());
		EXPECT_EQ(Bits{ccm::expm1(x)}.uintval(), nan.uintval());
		EXPECT_EQ(Bits{ccm::log(x)}.uintval(), nan.uintval());
		EXPECT_EQ(Bits{ccm::log10(x)}.uintval(), nan.uintval());
		EXPECT_EQ(Bits{ccm::log1p(x)}.uintval(), nan.uintval());
		EXPECT_EQ(Bits{ccm::tgamma(x)}.uintval(), nan.uintval());
		EXPECT_EQ(Bits{ccm::lgamma(x)}.uintval(), nan.uintval());
		EXPECT_EQ(Bits{ccm::cbrt(x)}.uintval(), nan.uintval());
		EXPECT_EQ(Bits{ccm::pow(x, half)}.uintval(), nan.uintval());
		EXPECT_EQ(Bits{ccm::pow(half, x)}.uintval(), nan.uintval());
		EXPECT_EQ(ccm::pow(x, one - one), one);
		EXPECT_EQ(ccm::pow(one, x), one);
		EXPECT_EQ(Bits{ccm::atan(x)}.uintval(), nan.uintval());
		EXPECT_EQ(Bits{ccm::atan2(one, x)}.uintval(), nan.uintval());
		EXPECT_EQ(Bits{ccm::atan2(x, one)}.uintval(), nan.uintval());
		EXPECT_EQ(Bits{ccm::hypot(x, one)}.uintval(), nan.uintval());
		EXPECT_EQ(Bits{ccm::hypot(one, one, x)}.uintval(), nan.uintval());
		EXPECT_EQ(Bits{ccm::sin(x)}.uintval(), nan.uintval());
		EXPECT_EQ(Bits{ccm::cos(x)}.uintval(), nan.uintval());
		EXPECT_EQ(Bits{ccm::tan(x)}.uintval(), nan.uintval());
	};

	check(1.0F);
	check(1.0);
	check(1.0L);
}

TEST(CcmathBasicTests, DeterministicNanPromotion)
{
	const ccm::test::ScopedFenvEnvironment environment;
	using ccm::_internal::types::Sign;
	using Single			= FPBits<float>;
	using Double			= FPBits<double>;
	constexpr auto payload	= static_cast<Double::storage_type>(0x12345) << (Double::fraction_length - Single::fraction_length);
	constexpr auto expected = Double::quiet_nan(Sign::NEG, payload).uintval();
	constexpr auto first	= Single::quiet_nan(Sign::NEG, 0x12345).get_val();
	constexpr auto second	= Double::quiet_nan(Sign::POS, 0x54321).get_val();

	static_assert(Double{ccm::fma(first, 1.0, second)}.uintval() == expected);
	static_assert(Double{ccm::atan2(first, second)}.uintval() == expected);
	const auto x		 = ccm::test::runtime_value(first);
	const auto y		 = ccm::test::runtime_value(second);
	const auto signaling = ccm::test::runtime_value(Single::signaling_nan(Sign::NEG, 0x12345).get_val());
	EXPECT_EQ(Double{ccm::fma(signaling, 1.0, y)}.uintval(), expected);
	EXPECT_EQ(Double{ccm::fmin(x, y)}.uintval(), expected);
	EXPECT_EQ(Double{ccm::fmax(x, y)}.uintval(), expected);
	EXPECT_EQ(Double{ccm::copysign(x, -1.0)}.uintval(), expected);
	EXPECT_EQ(Double{ccm::nextafter(x, y)}.uintval(), expected);
	EXPECT_EQ(Double{ccm::pow(x, 0.5)}.uintval(), expected);
	EXPECT_EQ(Double{ccm::hypot(1.0, x, y)}.uintval(), expected);
	EXPECT_EQ(Double{ccm::lerp(x, y, 0.5)}.uintval(), expected);
	int quotient = 17;
	EXPECT_EQ(Double{ccm::remquo(x, y, &quotient)}.uintval(), expected);
	EXPECT_EQ(quotient, 0);
}

TEST(CcmathBasicTests, DeterministicSignalingNan)
{
	const ccm::test::ScopedFenvEnvironment environment;
	using ccm::_internal::types::Sign;
	const auto check = [](auto x)
	{
		using T					= decltype(x);
		using Bits				= FPBits<T>;
		constexpr auto expected = Bits::quiet_nan(Sign::NEG, 0x12345).uintval();
		T whole{};
		return Bits{ccm::ceil(x)}.uintval() == expected && Bits{ccm::floor(x)}.uintval() == expected && Bits{ccm::nearbyint(x)}.uintval() == expected &&
			   Bits{ccm::rint(x)}.uintval() == expected && Bits{ccm::round(x)}.uintval() == expected && Bits{ccm::trunc(x)}.uintval() == expected &&
			   Bits{ccm::tan(x)}.uintval() == expected && Bits{ccm::ldexp(x, 1)}.uintval() == expected && Bits{ccm::scalbn(x, 1)}.uintval() == expected &&
			   Bits{ccm::scalbln(x, 1L)}.uintval() == expected && Bits{ccm::modf(x, &whole)}.uintval() == expected && Bits{whole}.uintval() == expected;
	};

	constexpr auto f = FPBits<float>::signaling_nan(Sign::NEG, 0x12345).get_val();
	constexpr auto d = FPBits<double>::signaling_nan(Sign::NEG, 0x12345).get_val();
	static_assert(check(f));
	static_assert(check(d));
	EXPECT_TRUE(check(ccm::test::runtime_value(f)));
	EXPECT_TRUE(check(ccm::test::runtime_value(d)));
}

TEST(CcmathBasicTests, DeterministicNanConstants)
{
	using Bits = FPBits<double>;
	using ccm::_internal::types::Sign;
	constexpr auto first = Bits::quiet_nan(Sign::NEG, 0x12345);
	constexpr double x	 = first.get_val();
	constexpr double y	 = Bits::quiet_nan(Sign::POS, 0x54321).get_val();

	static_assert(Bits{ccm::fma(1.0, x, y)}.uintval() == first.uintval());
	static_assert(Bits{ccm::atan2(x, y)}.uintval() == first.uintval());
	static_assert(Bits{ccm::hypot(x, y)}.uintval() == first.uintval());
	static_assert(Bits{ccm::nextafter(x, y)}.uintval() == first.uintval());
	static_assert(Bits{ccm::lerp(x, y, 0.5)}.uintval() == first.uintval());
	static_assert(Bits{ccm::remainder(x, y)}.uintval() == first.uintval());
	#ifdef CCMATH_HAS_PERMISSIVE_ERRNO_CONSTANTS
	static_assert(Bits{ccm::sqrt(-1.0)}.uintval() == Bits::quiet_nan().uintval());
	static_assert(Bits{ccm::log2(-1.0)}.uintval() == Bits::quiet_nan(Sign::NEG).uintval());
	#endif
}
#endif

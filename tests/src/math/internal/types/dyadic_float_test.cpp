/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "ccmath/__internal/types/dyadic_float.hpp"
#include "utils/fenv_fixture.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cerrno>
#include <cmath>
#include <type_traits>

namespace
{
	using Float128 = ccm::_internal::types::DyadicFloat<128>;

	constexpr bool kNoFpExceptions = false;

	double to_double(const Float128 & value)
	{
		return value.template as<double, kNoFpExceptions>();
	}
} // namespace

TEST(CcmathInternalTypesTests, DyadicFloatConversionConstraints)
{
	static_assert(!std::is_constructible_v<int, Float128>);
	static_assert(std::is_constructible_v<double, Float128>);
	const std::array<Float128, 2> endpoints{Float128{1.0}, Float128{2.0}};
	EXPECT_EQ(static_cast<double>(endpoints[0]), 1.0);
	EXPECT_EQ(static_cast<double>(endpoints[1]), 2.0);
}

TEST(CcmathInternalTypesTests, DyadicFloatQuickSubAndNegation)
{
	const Float128 a(1.5);
	const Float128 b(0.25);
	const Float128 diff = ccm::_internal::types::quick_sub(a, b);

	EXPECT_DOUBLE_EQ(to_double(diff), 1.25);
	EXPECT_EQ((-a).sign, ccm::_internal::types::Sign::NEG);
}

TEST(CcmathInternalTypesTests, DyadicFloatAdditionAcrossWholeMantissa)
{
	using Wide = ccm::_internal::types::DyadicFloat<256>;
	constexpr Wide one{1.0};
	constexpr Wide tiny{0x1p-256};
	static_assert(quick_add(tiny, one).generic_as<double, false>() == 1.0);
	static_assert(quick_add(one, tiny).generic_as<double, false>() == 1.0);

	for (const double sign : {-1.0, 1.0})
	{
		const Float128 large{sign * 1.5};

		for (const double value : {0x1p-128, 0x1p-129, -0x1p-128, -0x1p-129})
		{
			const Float128 small{value};
			EXPECT_EQ(to_double(quick_add(small, large)), sign * 1.5);
			EXPECT_EQ(to_double(quick_add(large, small)), sign * 1.5);
		}
	}
}

TEST(CcmathInternalTypesTests, DyadicFloatRoundedMulMatchesQuickMulNearOne)
{
	const Float128 a(1.125);
	const Float128 b(1.0625);
	const Float128 quick   = ccm::_internal::types::quick_mul(a, b);
	const Float128 rounded = ccm::_internal::types::rounded_mul(a, b);

	EXPECT_NEAR(to_double(quick), 1.1953125, 1e-12);
	EXPECT_NEAR(to_double(rounded), to_double(quick), 1e-9);
}

TEST(CcmathInternalTypesTests, DyadicFloatGenericAsMatchesDouble)
{
	const Float128 value(1.0 + std::ldexp(1.0, -40));
	const double generic = value.template generic_as<double, kNoFpExceptions>();
	const double fast	 = to_double(value);
	EXPECT_DOUBLE_EQ(generic, fast);
}

TEST(CcmathInternalTypesTests, DyadicFloatTininessAfterRounding)
{
	using namespace ccm::_internal::support::fenv;
	using ccm::_internal::types::Sign;
	using Mantissa					  = Float128::mantissa_type;
	constexpr bool reports_errno	  = (ccm_math_err_handling() & get_mode(ccm_math_err_mode::eErrno)) != 0;
	constexpr bool reports_exceptions = (ccm_math_err_handling() & get_mode(ccm_math_err_mode::eErrnoExcept)) != 0;
	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());

	for (int mode : ccm::test::kStdRoundingModes)
	{
		ccm::test::ScopedRoundingMode rounding(mode);
		if (!rounding.active() || get_rounding_mode() != mode)
		{
			continue;
		}

		for (const Sign sign : {Sign::POS, Sign::NEG})
		{
			const bool away = mode == (sign.is_neg() ? FE_DOWNWARD : FE_UPWARD);

			for (unsigned eighths = 1; eighths < 8; ++eighths)
			{
				const Float128 value{sign, -1077, (Mantissa{1} << 55U) - Mantissa{eighths}};
				const bool normal	   = mode == FE_TONEAREST ? eighths <= 4 : away;
				const bool tiny		   = mode == FE_TONEAREST ? eighths > 2 : !away || eighths >= 4;
				const double magnitude = normal ? 0x1p-1022 : 0x0.fffffffffffffp-1022;
				ASSERT_TRUE(ccm::test::ClearFenvExceptions());
				const int saved_errno	 = errno;
				errno					 = EDOM;
				const double rounded	 = value.generic_as<double, true>();
				const int observed_errno = errno;
				errno					 = saved_errno;
				const int flags			 = ccm::test::CurrentFenvExceptions();
				EXPECT_EQ(rounded, sign.is_neg() ? -magnitude : magnitude);
				EXPECT_EQ(observed_errno, !normal && reports_errno ? ERANGE : EDOM);
				if constexpr (reports_exceptions)
				{
					EXPECT_EQ(flags & (FE_INEXACT | FE_UNDERFLOW), FE_INEXACT | (tiny ? FE_UNDERFLOW : 0));
				}
			}
		}
	}
}

TEST(CcmathInternalTypesTests, DyadicIntegerTruncatesTowardZero)
{
	for (double input : {-1.5, -1.0, -0.75, -0.5, -0.25, 0.0, 0.25, 0.5, 0.75, 1.0, 1.5})
	{
		EXPECT_EQ(Float128(input).as_mantissa_type(), Float128::mantissa_type(static_cast<int>(input))) << input;
	}
}

TEST(CcmathInternalTypesTests, DyadicRoundDiscardsWholeMantissa)
{
	using ccm::_internal::types::Sign;
	using Mantissa = Float128::mantissa_type;

	for (int mode : ccm::test::kStdRoundingModes)
	{
		ccm::test::ScopedRoundingMode rounding(mode);
		if (!rounding.active() || ccm::_internal::support::fenv::get_rounding_mode() != mode)
		{
			continue;
		}

		for (const Sign sign : {Sign::POS, Sign::NEG})
		{
			const bool away		= sign.is_neg() ? mode == FE_DOWNWARD : mode == FE_UPWARD;
			const Mantissa half = Mantissa(1) << 127U;

			for (const unsigned shift : {128U, 129U})
			{
				EXPECT_EQ(rounding_direction(Mantissa(0), shift, sign), 0);
				EXPECT_EQ(rounding_direction(half, shift, sign), away ? 1 : -1);
				EXPECT_EQ(rounding_direction(half + Mantissa(1), shift, sign), away || (mode == FE_TONEAREST && shift == 128) ? 1 : -1);
			}
		}
	}
}

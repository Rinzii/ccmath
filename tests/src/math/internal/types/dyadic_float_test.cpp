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

#include <cmath>

namespace
{
	using Float128 = ccm::_internal::types::DyadicFloat<128>;

	constexpr bool kNoFpExceptions = false;

	double to_double(const Float128 & value)
	{
		return value.template as<double, kNoFpExceptions>();
	}
} // namespace

TEST(CcmathInternalTypesTests, DyadicFloatQuickSubAndNegation)
{
	const Float128 a(1.5);
	const Float128 b(0.25);
	const Float128 diff = ccm::_internal::types::quick_sub(a, b);

	EXPECT_DOUBLE_EQ(to_double(diff), 1.25);
	EXPECT_EQ((-a).sign, ccm::_internal::types::Sign::NEG);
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

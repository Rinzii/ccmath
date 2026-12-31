/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "ccmath/ccmath.hpp"
#include "utils/conformance_suite.hpp"
#include "utils/math_samples.hpp"
#include "utils/test_runtime.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cfenv>
#include <cmath>
#include <cstddef>

namespace
{
	template <typename T>
	auto LogReference(T (*log_fn)(T))
	{
		return [log_fn](T x)
		{
			return x == static_cast<T>(1) ? static_cast<T>(0) : log_fn(x);
		};
	}
} // namespace

TEST(CcmathAllModesUlpTests, ExpDouble)
{
	ccm::test::ExpectUlpUnaryOverAllRoundingModes(ccm::test::samples::kAllModesProbeDouble, ccm::exp<double>, static_cast<double (*)(double)>(std::exp));
}

TEST(CcmathAllModesUlpTests, LogDouble)
{
	ccm::test::ExpectUlpUnaryOverAllRoundingModes(ccm::test::samples::kAllModesProbeDouble, ccm::log<double>, LogReference<double>(std::log));
}

TEST(CcmathAllModesUlpTests, Log2Double)
{
	ccm::test::ExpectUlpUnaryOverAllRoundingModes(ccm::test::samples::kAllModesProbeDouble, ccm::log2<double>, LogReference<double>(std::log2));
}

TEST(CcmathAllModesUlpTests, Log10Double)
{
	ccm::test::ExpectUlpUnaryOverAllRoundingModes(ccm::test::samples::kAllModesProbeDouble, ccm::log10<double>, LogReference<double>(std::log10));
}

namespace
{
	// MPFR at 53 bits, ordered by nearest, upward, downward, then toward zero.
	using TrigResults = std::array<std::array<double, 4>, ccm::test::samples::kAllModesProbeDouble.size()>;

	template <typename Function>
	void CheckTrigRounding(Function function, const TrigResults & expected)
	{
		ccm::test::ForEachRoundingMode(
			[&](int mode)
			{
				const std::size_t column = mode == FE_TONEAREST ? 0 : mode == FE_UPWARD ? 1 : mode == FE_DOWNWARD ? 2 : 3;

				for (std::size_t j = 0; j < expected.size(); ++j)
				{
					const double x = ccm::test::runtime_value(ccm::test::samples::kAllModesProbeDouble[j]);
					SCOPED_TRACE(x);
					ccm::test::ExpectSameFloatingAsStd(function(x), expected[j][column], 1);
				}
			});
	}
} // namespace

TEST(CcmathAllModesUlpTests, SinDouble)
{
	constexpr TrigResults expected{{
		{0x1.eaee8744b05fp-2, 0x1.eaee8744b05fp-2, 0x1.eaee8744b05efp-2, 0x1.eaee8744b05efp-2},		  // 0.5
		{0x1.aed548f090ceep-1, 0x1.aed548f090cefp-1, 0x1.aed548f090ceep-1, 0x1.aed548f090ceep-1},	  // 1.0
		{0x1.e5e14fe11418cp-1, 0x1.e5e14fe11418dp-1, 0x1.e5e14fe11418cp-1, 0x1.e5e14fe11418cp-1},	  // 1.25
		{0x1.d18f6ead1b446p-1, 0x1.d18f6ead1b446p-1, 0x1.d18f6ead1b445p-1, 0x1.d18f6ead1b445p-1},	  // 2.0
		{0x1.210386db6d55bp-3, 0x1.210386db6d55cp-3, 0x1.210386db6d55bp-3, 0x1.210386db6d55bp-3},	  // 3.0
		{-0x1.1689ef5f34f52p-1, -0x1.1689ef5f34f52p-1, -0x1.1689ef5f34f53p-1, -0x1.1689ef5f34f52p-1}, // 10.0
	}};
	CheckTrigRounding(ccm::sin<double>, expected);
}

TEST(CcmathAllModesUlpTests, CosDouble)
{
	constexpr TrigResults expected{{
		{0x1.c1528065b7d5p-1, 0x1.c1528065b7d5p-1, 0x1.c1528065b7d4fp-1, 0x1.c1528065b7d4fp-1},		  // 0.5
		{0x1.14a280fb5068cp-1, 0x1.14a280fb5068cp-1, 0x1.14a280fb5068bp-1, 0x1.14a280fb5068bp-1},	  // 1.0
		{0x1.42e3dd88bd952p-2, 0x1.42e3dd88bd952p-2, 0x1.42e3dd88bd951p-2, 0x1.42e3dd88bd951p-2},	  // 1.25
		{-0x1.aa22657537205p-2, -0x1.aa22657537204p-2, -0x1.aa22657537205p-2, -0x1.aa22657537204p-2}, // 2.0
		{-0x1.fae04be85e5d2p-1, -0x1.fae04be85e5d2p-1, -0x1.fae04be85e5d3p-1, -0x1.fae04be85e5d2p-1}, // 3.0
		{-0x1.ad9ac890c6b1fp-1, -0x1.ad9ac890c6b1fp-1, -0x1.ad9ac890c6b2p-1, -0x1.ad9ac890c6b1fp-1},  // 10.0
	}};
	CheckTrigRounding(ccm::cos<double>, expected);
}

// [c.math]/1: validates that the double overload preserves the standard C library behavior across active rounding modes.
TEST(CcmathAllModesUlpTests, PowDouble)
{
	ccm::test::ExpectUlpBinaryOverAllRoundingModes(
		ccm::test::samples::kAllModesPowBases, ccm::test::samples::kAllModesPowExponents, ccm::pow<double>, static_cast<double (*)(double, double)>(std::pow));
}

TEST(CcmathAllModesUlpTests, Expm1Double)
{
	ccm::test::ExpectUlpUnaryOverAllRoundingModes(ccm::test::samples::kAllModesProbeDouble, ccm::expm1<double>, static_cast<double (*)(double)>(std::expm1));
}

TEST(CcmathAllModesUlpTests, Log1pDouble)
{
	ccm::test::ExpectUlpUnaryOverAllRoundingModes(ccm::test::samples::kAllModesProbeDouble, ccm::log1p<double>, static_cast<double (*)(double)>(std::log1p));
}

TEST(CcmathAllModesUlpTests, Log2Float)
{
	ccm::test::ExpectUlpUnaryOverAllRoundingModes(ccm::test::samples::kExpoFloat, ccm::log2<float>, LogReference<float>(std::log2));
}

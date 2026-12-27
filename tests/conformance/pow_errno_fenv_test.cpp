/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "ccmath/__internal/predef/attributes/never_inline.hpp"
#include "ccmath/__internal/support/fenv/fenv_support.hpp"
#include "ccmath/ccmath.hpp"
#include "ccmath/math/power/__pow/kernel.hpp"
#include "utils/conformance_suite.hpp"
#include "utils/test_runtime.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cerrno>
#include <cmath>
#include <limits>

namespace
{
	using ccm::test::runtime_signaling_nan;
	using ccm::test::runtime_value;

	template <typename T>
	void consume(T value)
	{
		[[maybe_unused]] volatile T sink = value;
	}

	CCM_NEVER_INLINE double invoke_pow_gen(double base, double exp)
	{
		return ccm::_internal::gen::pow_gen(base, exp);
	}

	CCM_NEVER_INLINE float invoke_powf_gen(float base, float exp)
	{
		return ccm::_internal::gen::pow_gen(base, exp);
	}
} // namespace

TEST(CcmathPowErrnoTests, GenericPowSetsErrnoWhenRuntimeErrnoIsEnabled)
{
	if constexpr ((ccm::_internal::support::fenv::ccm_math_err_handling() &
				   ccm::_internal::support::fenv::get_mode(ccm::_internal::support::fenv::ccm_math_err_mode::eErrno)) == 0)
	{
		GTEST_SKIP() << "this build does not advertise errno-setting math error handling";
	}

	errno = 0;
	{
		volatile double base = -1.0;
		volatile double exp	 = 0.5;
		(void)invoke_pow_gen(base, exp);
	}
	EXPECT_EQ(errno, EDOM) << "double negative base domain error";

	errno = 0;
	{
		volatile float base = -1.0F;
		volatile float exp	= 0.5F;
		(void)invoke_powf_gen(base, exp);
	}
	EXPECT_EQ(errno, EDOM) << "float negative base domain error";
}

TEST(CcmathPowFenvTests, GenericZeroAndInfiniteBases)
{
	using namespace ccm::_internal::support::fenv;
	constexpr bool reports_errno	  = (ccm_math_err_handling() & get_mode(ccm_math_err_mode::eErrno)) != 0;
	constexpr bool reports_exceptions = (ccm_math_err_handling() & get_mode(ccm_math_err_mode::eErrnoExcept)) != 0;
	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());

	const auto check = [](auto inf)
	{
		using T			 = decltype(inf);
		constexpr T tiny = std::numeric_limits<T>::min() / 2;
		for (T base : {T{0}, -T{0}, inf, -inf})
		{
			for (T exponent : {-inf, -std::numeric_limits<T>::max(), T{-3}, T{-2}, T{-1}, T{-0.5}, -tiny, tiny, T{0.5}, T{3}, inf})
			{
				SCOPED_TRACE(::testing::Message() << "digits=" << std::numeric_limits<T>::digits << " base=" << base << " exponent=" << exponent);
				ASSERT_TRUE(ccm::test::ClearFenvExceptions());
				ASSERT_EQ(std::feraiseexcept(FE_INEXACT), 0);
				const int saved_errno	 = errno;
				errno					 = EILSEQ;
				const T actual			 = ccm::_internal::gen::pow_gen(runtime_value(base), runtime_value(exponent));
				const int observed_errno = errno;
				const int flags			 = ccm::test::CurrentFenvExceptions();
				errno					 = saved_errno;

				const bool pole		= base == 0 && std::signbit(exponent) && exponent != -inf;
				const bool negative = std::signbit(base) && (exponent == -1 || std::abs(exponent) == 3);
				const T magnitude	= (base == 0) == std::signbit(exponent) ? inf : T{0};
				ccm::test::ExpectFpEq(actual, negative ? -magnitude : magnitude);
				EXPECT_EQ(observed_errno, pole && reports_errno ? ERANGE : EILSEQ);
				if constexpr (reports_exceptions)
				{
					EXPECT_EQ(flags, FE_INEXACT | (pole ? FE_DIVBYZERO : 0));
				}
			}
		}
	};

	ccm::test::ForEachRoundingModeOrSkip(
		[&](int)
		{
			check(std::numeric_limits<float>::infinity());
			check(std::numeric_limits<double>::infinity());
#if !defined(CCM_CONFIG_DISABLE_REDUCED_PRECISION_POWL) || defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT64) || defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT80) ||           \
	defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT128)
			check(std::numeric_limits<long double>::infinity());
#endif
		});
}

TEST(CcmathPowFenvTests, GenericPowRangeResultsAndFlagsAllModes)
{
	using namespace ccm::_internal::support::fenv;
	constexpr bool reports_errno	  = (ccm_math_err_handling() & get_mode(ccm_math_err_mode::eErrno)) != 0;
	constexpr bool reports_exceptions = (ccm_math_err_handling() & get_mode(ccm_math_err_mode::eErrnoExcept)) != 0;
	constexpr double max_finite		  = std::numeric_limits<double>::max();

	struct RangeCase
	{
		double base;
		double exponent;
		bool overflow;
		bool negative;
	};

	constexpr RangeCase cases[] = {
		{2.0, 1024.25, true, false},
		{2.0, 1026.0, true, false},
		{-2.0, 1027.0, true, true},
		{2.0, -1077.0, false, false},
		{-2.0, -1077.0, false, true},
		{-2.0, -1075.0, false, true},
		{-0x1p-215, 5.0, false, true},
		{0x1p-860, 1.25, false, false},
		{0x1p-1024, -2.0, true, false},
		{0x1p-512, 3.0, false, false},
		{0x1.0000000000002p-1000, -1.5, true, false},
		{max_finite, 1.5, true, false},
		{max_finite, -1.5, false, false},
	};

	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());
	ccm::test::ForEachRoundingModeOrSkip(
		[&](int mode)
		{
#ifdef CCM_CONFIG_DISABLE_FENV
			if (mode != FE_TONEAREST)
			{
				return;
			}
#endif
			for (const auto & c : cases)
			{
				SCOPED_TRACE(::testing::Message() << std::hexfloat << "x=" << c.base << " y=" << c.exponent << " mode=" << mode);
				ASSERT_TRUE(ccm::test::ClearFenvExceptions());
				ASSERT_EQ(std::feraiseexcept(FE_DIVBYZERO), 0);
				const int saved_errno	 = errno;
				errno					 = EDOM;
				const double actual		 = invoke_pow_gen(runtime_value(c.base), runtime_value(c.exponent));
				const int observed_errno = errno;
				const int flags			 = ccm::test::CurrentFenvExceptions();
				errno					 = saved_errno;

				const bool away		   = mode == (c.negative ? FE_DOWNWARD : FE_UPWARD);
				const double overflow  = mode == FE_TONEAREST || away ? std::numeric_limits<double>::infinity() : max_finite;
				const double underflow = away ? std::numeric_limits<double>::denorm_min() : 0.0;
				const double magnitude = c.overflow ? overflow : underflow;
				ccm::test::ExpectFpEq(actual, c.negative ? -magnitude : magnitude);
				EXPECT_EQ(observed_errno, reports_errno ? ERANGE : EDOM);
				if constexpr (reports_exceptions)
				{
					constexpr int ieee_exceptions = FE_INVALID | FE_DIVBYZERO | FE_OVERFLOW | FE_UNDERFLOW | FE_INEXACT;
					EXPECT_EQ(flags & ieee_exceptions, FE_DIVBYZERO | FE_INEXACT | (c.overflow ? FE_OVERFLOW : FE_UNDERFLOW));
				}
			}
		});
}

TEST(CcmathPowFenvTests, TininessAtMinimumNormal)
{
	using namespace ccm::_internal::support::fenv;
	if constexpr ((ccm_math_err_handling() & get_mode(ccm_math_err_mode::eErrnoExcept)) == 0)
	{
		GTEST_SKIP() << "floating-point exceptions are disabled";
	}

	struct BoundaryCase
	{
		double base;
		double exponent;
		int mode;
		bool tiny;
	};

	constexpr BoundaryCase cases[] = {
		{0x1.d2cd4a3ec542dp-69, 15.0, FE_TONEAREST, true},
		{-0x1.d2cd4a3ec542dp-69, 15.0, FE_TONEAREST, true},
		{0x1.6c19f9608f652p+33, -30.5, FE_TONEAREST, true},
		{0x1.428a2f98d728bp+681, -1.5, FE_TONEAREST, false},
		{0x1.fc32b9ec8ff0bp+10, -93.0, FE_UPWARD, true},
		{-0x1.fc32b9ec8ff0bp+10, -93.0, FE_DOWNWARD, true},
		{0x1.d2cd4a3ec542dp-69, 15.0, FE_UPWARD, false},
		{-0x1.d2cd4a3ec542dp-69, 15.0, FE_DOWNWARD, false},
		{0x1.0000005a33b7ap-1022, 0x1.000000002098ep+0, FE_UPWARD, false},
		{0x1.000005b6c6ee9p-1022, 0x1.00000002109e2p+0, FE_UPWARD, false},
	};

	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());
	ccm::test::ForEachRoundingModeOrSkip(
		[&](int mode)
		{
			for (const auto & c : cases)
			{
				if (mode != c.mode)
				{
					continue;
				}

				SCOPED_TRACE(::testing::Message() << std::hexfloat << c.base << " ^ " << c.exponent << " mode=" << mode);
				ASSERT_TRUE(ccm::test::ClearFenvExceptions());
				const int saved_errno	 = errno;
				errno					 = EDOM;
				const double actual		 = invoke_pow_gen(runtime_value(c.base), runtime_value(c.exponent));
				const int observed_errno = errno;
				const int flags			 = ccm::test::CurrentFenvExceptions();
				errno					 = saved_errno;

				EXPECT_EQ(actual, c.base < 0.0 ? -0x1p-1022 : 0x1p-1022);
				EXPECT_EQ(observed_errno, EDOM);
				EXPECT_EQ(flags & (FE_UNDERFLOW | FE_INEXACT), FE_INEXACT | (c.tiny ? FE_UNDERFLOW : 0));
			}
		});
}

TEST(CcmathPowFenvTests, NegativeOneLargeIntegerPowersAreExact)
{
	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());
	ccm::test::ForEachRoundingModeOrSkip(
		[](int)
		{
			for (double exponent : {1025.0, -1026.0, 0x1p53})
			{
				ASSERT_TRUE(ccm::test::ClearFenvExceptions());
				const double power = invoke_pow_gen(runtime_value(-1.0), runtime_value(exponent));
				const int flags	   = ccm::test::CurrentFenvExceptions();
				EXPECT_EQ(power, exponent == 1025.0 ? -1.0 : 1.0);
				EXPECT_EQ(flags, 0);
			}
		});
}

TEST(CcmathPowFenvTests, OverflowAndUnderflowFlagsMatchStdForPowPublicApi)
{
	ccm::test::ExpectFenvFlagsMatchStd(
		[]
		{
			consume(ccm::pow(runtime_value(std::numeric_limits<double>::max()), runtime_value(2.0)));
		},
		[]
		{
			consume(std::pow(runtime_value(std::numeric_limits<double>::max()), runtime_value(2.0)));
		},
		FE_OVERFLOW);

	ccm::test::ExpectFenvFlagsMatchStd(
		[]
		{
			consume(ccm::pow(runtime_value(2.0), runtime_value(-1075.0)));
		},
		[]
		{
			consume(std::pow(runtime_value(2.0), runtime_value(-1075.0)));
		},
		FE_UNDERFLOW);

	ccm::test::ExpectFenvFlagsMatchStd(
		[]
		{
			consume(ccm::powf(runtime_value(std::numeric_limits<float>::max()), runtime_value(2.0F)));
		},
		[]
		{
			consume(std::pow(runtime_value(std::numeric_limits<float>::max()), runtime_value(2.0F)));
		},
		FE_OVERFLOW);

	ccm::test::ExpectFenvFlagsMatchStd(
		[]
		{
			consume(ccm::powf(runtime_value(2.0F), runtime_value(-150.0F)));
		},
		[]
		{
			consume(std::pow(runtime_value(2.0F), runtime_value(-150.0F)));
		},
		FE_UNDERFLOW);
}

TEST(CcmathPowFenvTests, GenericPowfRangeAndExactResults)
{
	using namespace ccm::_internal::support::fenv;
	constexpr bool reports_errno	  = (ccm_math_err_handling() & get_mode(ccm_math_err_mode::eErrno)) != 0;
	constexpr bool reports_exceptions = (ccm_math_err_handling() & get_mode(ccm_math_err_mode::eErrnoExcept)) != 0;
	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());
	ccm::test::ForEachRoundingModeOrSkip(
		[](int mode)
		{
#ifdef CCM_CONFIG_DISABLE_FENV
			if (mode != FE_TONEAREST)
			{
				return;
			}
#endif
			const auto check = [mode](float base, float exponent, float expected, int exceptions)
			{
				SCOPED_TRACE(::testing::Message() << std::hexfloat << base << " ^ " << exponent << " mode=" << mode);
				ASSERT_TRUE(ccm::test::ClearFenvExceptions());
				ASSERT_EQ(std::feraiseexcept(FE_DIVBYZERO), 0);
				const int saved_errno	 = errno;
				errno					 = EDOM;
				const float actual		 = invoke_powf_gen(runtime_value(base), runtime_value(exponent));
				const int observed_errno = errno;
				const int flags			 = ccm::test::CurrentFenvExceptions();
				errno					 = saved_errno;

				ccm::test::ExpectFpEq(actual, expected);
				EXPECT_EQ(observed_errno, reports_errno && (exceptions & (FE_OVERFLOW | FE_UNDERFLOW)) != 0 ? ERANGE : EDOM);
				if constexpr (reports_exceptions)
				{
					constexpr int ieee_exceptions = FE_INVALID | FE_DIVBYZERO | FE_OVERFLOW | FE_UNDERFLOW | FE_INEXACT;
					EXPECT_EQ(flags & ieee_exceptions, FE_DIVBYZERO | exceptions);
				}
			};

			constexpr float inf		   = std::numeric_limits<float>::infinity();
			constexpr float max_finite = std::numeric_limits<float>::max();
			const bool upward		   = mode == FE_UPWARD;
			const bool downward		   = mode == FE_DOWNWARD;
			const float overflow	   = upward || mode == FE_TONEAREST ? inf : max_finite;
			check(0x1p64F, 2.0F, overflow, FE_OVERFLOW | FE_INEXACT);
			check(-0x1p64F, 3.0F, downward || mode == FE_TONEAREST ? -inf : -max_finite, FE_OVERFLOW | FE_INEXACT);
			check(0x1.4p90F, 1.5F, overflow, FE_OVERFLOW | FE_INEXACT);
			check(0x1p-75F, 2.0F, upward ? 0x1p-149F : 0.0F, FE_UNDERFLOW | FE_INEXACT);
			check(-0x1p-50F, 3.0F, downward ? -0x1p-149F : -0.0F, FE_UNDERFLOW | FE_INEXACT);
			check(-0x1p-43F, 25.0F, downward ? -0x1p-149F : -0.0F, FE_UNDERFLOW | FE_INEXACT);
			check(0x1.8p-74F, 2.0F, upward ? 0x1.4p-147F : 0x1p-147F, FE_UNDERFLOW | FE_INEXACT);
			check(0x1p-120F, 1.25F, upward ? 0x1p-149F : 0.0F, FE_UNDERFLOW | FE_INEXACT);
			check(0x1p-100F, 1.375F, upward ? 2897.0F * 0x1p-149F : 2896.0F * 0x1p-149F, FE_UNDERFLOW | FE_INEXACT);
			check(2.0F, -137.5F, upward ? 2897.0F * 0x1p-149F : 2896.0F * 0x1p-149F, FE_UNDERFLOW | FE_INEXACT);
			check(10.0F, -45.0F, upward || mode == FE_TONEAREST ? 0x1p-149F : 0.0F, FE_UNDERFLOW | FE_INEXACT);
			check(0x1p-104F, 1.25F, 0x1p-130F, 0);
			check(0x1.44p-88F, 1.5F, 0x1.6c8p-132F, 0);
			check(-1.0F, -25.0F, -1.0F, 0);
			check(3.0F, 0.5F, upward ? 0x1.bb67bp+0F : 0x1.bb67aep+0F, FE_INEXACT);
			check(-0x1.042f8p0F, 99.0F, downward ? -0x1.3ec14cp2F : -0x1.3ec14ap2F, FE_INEXACT);
		});
}

TEST(CcmathPowFenvTests, GenericPowDistinguishesSignalingAndQuietNaNs)
{
	using Bits = ccm::_internal::support::fp::FPBits<double>;
	using namespace ccm::_internal::support::fenv;
	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());

	const auto check = [](double base, double exponent, int expected_flags, bool expect_one)
	{
		ASSERT_TRUE(ccm::test::ClearFenvExceptions());
		const double result = invoke_pow_gen(runtime_value(base), runtime_value(exponent));
		const int flags		= ccm::test::CurrentFenvExceptions();
		if constexpr ((ccm_math_err_handling() & get_mode(ccm_math_err_mode::eErrnoExcept)) != 0)
		{
			EXPECT_EQ(flags & FE_INVALID, expected_flags);
		}
		if (expect_one)
		{
			EXPECT_EQ(result, 1.0);
		}
		else
		{
			EXPECT_TRUE(Bits(result).is_quiet_nan());
		}
	};

	const double quiet	   = std::numeric_limits<double>::quiet_NaN();
	const double signaling = runtime_signaling_nan<double>();
	check(quiet, 2.0, 0, false);
	check(2.0, quiet, 0, false);
	check(quiet, -0.0, 0, true);
	check(1.0, quiet, 0, true);
	check(signaling, 2.0, FE_INVALID, false);
	check(2.0, signaling, FE_INVALID, false);
	check(signaling, -0.0, FE_INVALID, true);
	check(1.0, signaling, FE_INVALID, true);
	check(quiet, signaling, FE_INVALID, false);
	check(signaling, quiet, FE_INVALID, false);
}

TEST(CcmathPowFenvTests, GenericPowfQuietsNaNsBeforeShortcuts)
{
	using Bits = ccm::_internal::support::fp::FPBits<float>;
	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());
	constexpr float inf = std::numeric_limits<float>::infinity();
	for (float nan : {std::numeric_limits<float>::quiet_NaN(), runtime_signaling_nan<float>()})
	{
		for (float exponent : {0.0F, 0.5F, 1.0F, 2.0F, -3.0F, inf, -inf})
		{
			SCOPED_TRACE(exponent);
			ASSERT_TRUE(ccm::test::ClearFenvExceptions());
			const float actual = invoke_powf_gen(runtime_value(nan), runtime_value(exponent));
			const int flags	   = ccm::test::CurrentFenvExceptions();
			if (exponent == 0.0F)
			{
				EXPECT_EQ(actual, 1.0F);
			}
			else
			{
				EXPECT_TRUE(Bits(actual).is_quiet_nan());
			}

			using namespace ccm::_internal::support::fenv;
			if constexpr ((ccm_math_err_handling() & get_mode(ccm_math_err_mode::eErrnoExcept)) != 0)
			{
				EXPECT_EQ(flags & FE_INVALID, Bits(nan).is_signaling_nan() ? FE_INVALID : 0);
			}
		}
	}
}

TEST(CcmathPowFenvTests, GenericPowfBaseTwoCorrectlyRoundedAtRangeThresholdsAllModes)
{
	// std::pow cannot serve as the oracle here: MSVC's UCRT ignores the prevailing
	// rounding mode at range thresholds (it returns inf for 2^129 under FE_DOWNWARD and
	// 0 for 2^-150 under FE_UPWARD). Base-two thresholds have exactly known IEEE 754
	// correctly rounded results in every mode, so compare against those directly.
	struct ThresholdCase
	{
		float exponent;
		float expected_nearest;
		float expected_upward;
		float expected_downward;
		float expected_toward_zero;
	};

	constexpr float kInf	= std::numeric_limits<float>::infinity();
	constexpr float kMax	= std::numeric_limits<float>::max();
	constexpr float kMinSub = std::numeric_limits<float>::denorm_min();

	// 2^128 and 2^129 overflow. 2^-150 and below sit beneath the smallest subnormal 2^-149.
	constexpr std::array<ThresholdCase, 5> kCases = {{
		{128.0F, kInf, kInf, kMax, kMax},
		{129.0F, kInf, kInf, kMax, kMax},
		{-150.0F, 0.0F, kMinSub, 0.0F, 0.0F},
		{-151.0F, 0.0F, kMinSub, 0.0F, 0.0F},
		{-152.0F, 0.0F, kMinSub, 0.0F, 0.0F},
	}};

	ccm::test::ForEachRoundingModeOrSkip(
		[&](int mode)
		{
			for (const ThresholdCase & threshold : kCases)
			{
				SCOPED_TRACE(threshold.exponent);

				const float base	 = runtime_value(2.0F);
				const float exponent = runtime_value(threshold.exponent);
				const float actual	 = invoke_powf_gen(base, exponent);

				float expected = threshold.expected_nearest;
				switch (ccm::test::ToRoundingModeKind(mode))
				{
				case ccm::test::RoundingModeKind::Upward	: expected = threshold.expected_upward; break;
				case ccm::test::RoundingModeKind::Downward	: expected = threshold.expected_downward; break;
				case ccm::test::RoundingModeKind::TowardZero: expected = threshold.expected_toward_zero; break;
				case ccm::test::RoundingModeKind::Nearest	: break;
				}

				ccm::test::ExpectFpEq(actual, expected);
			}
		});
}

TEST(CcmathPowFenvTests, SignalingNaNsRaiseInvalidWhenObservable)
{
	if constexpr (!std::numeric_limits<double>::has_signaling_NaN || !std::numeric_limits<float>::has_signaling_NaN)
	{
		GTEST_SKIP() << "signaling NaNs are not available on this platform";
	}

	ccm::test::ExpectFenvFlagsMatchStd(
		[]
		{
			consume(ccm::pow(runtime_value(std::numeric_limits<double>::signaling_NaN()), runtime_value(2.0)));
		},
		[]
		{
			consume(std::pow(runtime_value(std::numeric_limits<double>::signaling_NaN()), runtime_value(2.0)));
		},
		FE_INVALID);

	ccm::test::ExpectFenvFlagsMatchStd(
		[]
		{
			consume(ccm::pow(runtime_value(2.0), runtime_value(std::numeric_limits<double>::signaling_NaN())));
		},
		[]
		{
			consume(std::pow(runtime_value(2.0), runtime_value(std::numeric_limits<double>::signaling_NaN())));
		},
		FE_INVALID);

	// The Windows x64 CRT can omit FE_INVALID for signaling float NaNs.
	using namespace ccm::_internal::support::fenv;
	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());
	for (bool first : {false, true})
	{
		const float nan = runtime_signaling_nan<float>();
		ASSERT_TRUE(ccm::test::ClearFenvExceptions());
		const float result = first ? ccm::powf(nan, runtime_value(2.0F)) : ccm::powf(runtime_value(2.0F), nan);
		const int flags	   = ccm::test::CurrentFenvExceptions();
		EXPECT_TRUE(ccm::_internal::support::fp::FPBits<float>(result).is_quiet_nan());
		constexpr bool raises = (ccm_math_err_handling() & get_mode(ccm_math_err_mode::eErrnoExcept)) != 0;
		EXPECT_EQ(flags & FE_INVALID, raises ? FE_INVALID : 0);
	}
}

TEST(CcmathPowExceptionalValueTests, QuietAndSignalingNaNsProduceNaNResults)
{
	EXPECT_TRUE(std::isnan(ccm::pow(std::numeric_limits<double>::quiet_NaN(), 2.0)));
	EXPECT_TRUE(std::isnan(ccm::pow(2.0, std::numeric_limits<double>::quiet_NaN())));
	EXPECT_TRUE(std::isnan(ccm::powf(std::numeric_limits<float>::quiet_NaN(), 2.0F)));
	EXPECT_TRUE(std::isnan(ccm::powf(2.0F, std::numeric_limits<float>::quiet_NaN())));

	if constexpr (std::numeric_limits<double>::has_signaling_NaN)
	{
		EXPECT_TRUE(std::isnan(ccm::pow(std::numeric_limits<double>::signaling_NaN(), 2.0)));
		EXPECT_TRUE(std::isnan(ccm::pow(2.0, std::numeric_limits<double>::signaling_NaN())));
	}

	if constexpr (std::numeric_limits<float>::has_signaling_NaN)
	{
		EXPECT_TRUE(std::isnan(ccm::powf(runtime_signaling_nan<float>(), 2.0F)));
		EXPECT_TRUE(std::isnan(ccm::powf(2.0F, runtime_signaling_nan<float>())));
	}
}

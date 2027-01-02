/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

// The hexadecimal references come from MPFR.

#include "ccmath/__internal/math/trig/atan_impl.hpp"
#include "ccmath/__internal/math/trig/inv_trig_impl.hpp"
#include "ccmath/__internal/math/trig/sincos_double_impl.hpp"
#include "ccmath/__internal/math/trig/sincos_payne_hanek.hpp"
#include "ccmath/__internal/support/bit_cast.hpp"
#include "ccmath/__internal/support/fenv/fenv_support.hpp"
#include "ccmath/__internal/support/fp/fp_bits.hpp"
#include "ccmath/__internal/support/fp/narrow_eval.hpp"
#include "ccmath/__internal/types/big_int.hpp"
#include "ccmath/__internal/types/sign.hpp"
#include "ccmath/math/trig/__cos/kernel.hpp"
#include "ccmath/math/trig/__sin/kernel.hpp"
#include "ccmath/math/trig/__tan/kernel.hpp"
#include "ccmath/math/trig/acos.hpp"
#include "ccmath/math/trig/atan2.hpp"
#include "utils/fenv_fixture.hpp"
#include "utils/ulp_distance.hpp"

#include <gtest/gtest.h>

#include <cerrno>
#include <cfenv>
#include <cstdint> // IWYU pragma: keep
#include <cstring>
#include <limits>
#include <type_traits>

namespace
{
	std::uint64_t d_bits(double v)
	{
		std::uint64_t u{};
		std::memcpy(&u, &v, sizeof(u));
		return u;
	}

	std::uint32_t f_bits(float v)
	{
		std::uint32_t u{};
		std::memcpy(&u, &v, sizeof(u));
		return u;
	}

	double d_from(std::uint64_t u)
	{
		double v{};
		std::memcpy(&v, &u, sizeof(v));
		return v;
	}

	float f_from(std::uint32_t u)
	{
		float v{};
		std::memcpy(&v, &u, sizeof(v));
		return v;
	}

	std::uint64_t d_ulp(double a, double b)
	{
		return ccm::test::ulp::distance_or_max(a, b);
	}

	std::uint64_t f_ulp(float a, float b)
	{
		return ccm::test::ulp::distance_or_max(a, b);
	}
} // namespace

TEST(CcmathTrigKernelRegression, PairedPolynomialsMatchScalarEvaluation)
{
	using ccm::_internal::impl::sincos_double_detail::polynomials;
	using ccm::_internal::sincos_double_data::POLY;
	namespace simd = ccm::_internal::simd;
	using Scalar   = simd::Pack<simd::Scalar<double>>;

	for (const double input : {0.0, 0x1p-78, 0x1.4p-14, 0x1.3bd3cc9be45dep-9, 0x1.7p-9, 0x1.18p-6, 0x1.3bd3cc9be45dep-5})
	{
		volatile double y_sq = input;
		const auto scalar	 = polynomials<Scalar>(y_sq, POLY);
		const auto native	 = polynomials(y_sq, POLY);
		EXPECT_EQ(d_bits(native.sine), d_bits(scalar.sine));
		EXPECT_EQ(d_bits(native.cosine), d_bits(scalar.cosine));
	}
}

TEST(CcmathTrigKernelRegression, CenteredFractionBoundaries)
{
	using Fixed = ccm::_internal::types::UInt<128>;
	using ccm::_internal::impl::sincos_ph::center_fraction;
	constexpr auto check = [](auto divisor, Fixed input, bool negative, unsigned phase, Fixed magnitude, bool sign)
	{
		return center_fraction<decltype(divisor)::value>(input, negative) == phase && input == magnitude && negative == sign;
	};

	constexpr std::integral_constant<unsigned, 32> sincos{};
	constexpr Fixed half{{0, 0x0200000000000000ULL}};
	constexpr Fixed tie{{0, 0x0e00000000000000ULL}};
	static_assert(check(sincos, tie - 1, false, 3, half - 1, false));
	static_assert(check(sincos, tie, true, 60, half, false));
	static_assert(check(sincos, tie + 1, false, 4, half - 1, true));
	static_assert(check(sincos, Fixed::all_ones(), false, 0, 1, true));

	constexpr std::integral_constant<unsigned, 2> tangent{};
	constexpr Fixed tan_half{{0, 0x0800000000000000ULL}};
	constexpr Fixed tan_tie{{0, 0x3800000000000000ULL}};
	static_assert(check(tangent, tan_tie - 1, false, 3, tan_half - 1, false));
	static_assert(check(tangent, tan_tie, true, 0, tan_half, false));
	static_assert(check(tangent, tan_tie + 1, false, 0, tan_half - 1, true));
	static_assert(check(tangent, Fixed::all_ones(), false, 0, 1, true));
}

TEST(CcmathTrigKernelRegression, ReductionNearOddMultiplesOfHalfPi)
{
	ccm::test::ForEachRoundingMode(
		[](int mode)
		{
			volatile double x	  = 0x1.39c6fd67805a7p+18;
			const double expected = mode == FE_DOWNWARD ? -0x1.988efe18ff840p-55 : -0x1.988efe18ff83fp-55;
			EXPECT_LE(d_ulp(ccm::_internal::gen::cos_gen<double>(x), expected), 4);
			EXPECT_LE(d_ulp(ccm::_internal::gen::cos_gen<double>(-x), expected), 4);
		});
}

TEST(CcmathTrigKernelRegression, ReductionJustBelowLargeMultiplesOfHalfPi)
{
	ccm::test::ForEachRoundingMode(
		[](int mode)
		{
			volatile double sine_input	  = 0x1.b951f1572eba5p+24;
			volatile double cosine_input  = 0x1.b951f1572eba5p+23;
			volatile double tangent_input = -0x1.504cac51f1eafp+131;
			const bool nearest			  = mode == FE_TONEAREST;
			const double sine			  = nearest || mode == FE_UPWARD ? 0x1.f54f5227a4e84p-59 : 0x1.f54f5227a4e83p-59;
			const double cosine			  = nearest || mode == FE_DOWNWARD ? -0x1.f54f5227a4e84p-60 : -0x1.f54f5227a4e83p-60;
			const double tangent		  = nearest || mode == FE_DOWNWARD ? -0x1.e7c7d0f43f81ep+58 : -0x1.e7c7d0f43f81dp+58;
			EXPECT_LE(d_ulp(ccm::_internal::gen::sin_gen(sine_input), sine), 4);
			EXPECT_LE(d_ulp(ccm::_internal::gen::cos_gen(cosine_input), cosine), 4);
			EXPECT_EQ(ccm::_internal::gen::tan_gen(tangent_input), tangent);
		});
}

TEST(CcmathTrigKernelRegression, TangentNearPoles)
{
	using ccm::_internal::gen::tan_gen;
	constexpr double below = tan_gen(0x1.921fb54442d18p+0);
	constexpr double above = tan_gen(0x1.921fb54442d19p+0);
	EXPECT_LE(d_ulp(below, 0x1.d02967c31cdb5p+53), 1);
	EXPECT_LE(d_ulp(above, -0x1.617a15494767ap+52), 1);
	EXPECT_LE(d_ulp(tan_gen(0x1.e009c53148be1p+991), 0x1.b8cbf7ecfaffap+58), 1);
	EXPECT_EQ(tan_gen(0x1.921fb4p+0F), 0x1.9437b4p+23F);
	EXPECT_EQ(tan_gen(0x1.921fb6p+0F), -0x1.5d1494p+24F);
}

TEST(CcmathTrigKernelRegression, TangentRoundingBoundaries)
{
	using ccm::_internal::gen::tan_gen;
	static_assert(tan_gen(0x1.dffffffffff1fp-22) == 0x1.e000000000151p-22);
	static_assert(tan_gen(-0x1.31e09b56aad19p+679) == 0x1.87e3bde4c146ep-1);
	ccm::test::ForEachRoundingMode(
		[](int mode)
		{
			volatile double near_midpoint		= 0x1.dffffffffff1fp-22;
			volatile double near_representable	= 0x1.dfffffffffc7cp-21;
			volatile double near_odd_quarter_pi = 0x1.188a0905dc9abp+20;
			volatile double large				= -0x1.31e09b56aad19p+679;
			const bool up						= mode == FE_UPWARD;
			const bool nearest					= mode == FE_TONEAREST;
			EXPECT_EQ(tan_gen(near_midpoint), up ? 0x1.e000000000152p-22 : 0x1.e000000000151p-22);
			EXPECT_EQ(tan_gen(near_representable), nearest || up ? 0x1.e000000000546p-21 : 0x1.e000000000545p-21);
			EXPECT_EQ(tan_gen(near_odd_quarter_pi), nearest || up ? 0x1.000000002a8a1p+0 : 0x1.000000002a8ap+0);
			EXPECT_EQ(tan_gen(large), up ? 0x1.87e3bde4c146fp-1 : 0x1.87e3bde4c146ep-1);
		});
}

TEST(CcmathTrigKernelRegression, TangentLongDouble)
{
	using ccm::_internal::gen::tan_gen;
	constexpr auto largest = std::numeric_limits<long double>::max();
#if defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT80)
	static_assert(tan_gen(0x1.921fb54442d18468p+0L) == 0x1.4d0cf00cebae7eeap+63L);
	static_assert(tan_gen(0x1.921fb54442d1846ap+0L) == -0x1.14a3c09b557b46bep+65L);
	constexpr auto expected = -0x1.fbcca93299d0dfb6p+2L;
#elif defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT128)
	static_assert(tan_gen(0x1.921fb54442d18469898cc51701b8p+0L) == 0x1.1c46bd57277993a2ee60193c957bp+114L);
	static_assert(tan_gen(0x1.921fb54442d18469898cc51701b9p+0L) == -0x1.4a611a1bc0c6c27a11d14bf714f1p+112L);
	constexpr auto expected = -0x1.8db7162c7114540eca807fae7391p+1L;
#else
	constexpr auto expected = -0x1.4530cfe729484p-8L;
#endif
	static_assert(tan_gen(largest) == expected);
	volatile long double x = largest;
	EXPECT_EQ(tan_gen(x), expected);
	EXPECT_EQ(tan_gen(-x), -expected);
}

TEST(CcmathTrigKernelRegression, TangentDirectedRounding)
{
	ccm::test::ForEachRoundingMode(
		[](int mode)
		{
			volatile double x	   = 0x1.e5551ffbe66bap+96;
			volatile float y	   = -0x1.a46fbcp+42F;
			const double expected  = mode == FE_DOWNWARD ? -0x1.e27b3c4ac2cb4p+3 : -0x1.e27b3c4ac2cb3p+3;
			const float expected_f = mode == FE_UPWARD || mode == FE_TONEAREST ? 0x1.fda166p+5F : 0x1.fda164p+5F;
			using ccm::_internal::gen::tan_gen;
			EXPECT_EQ(tan_gen(x), expected);
			EXPECT_EQ(tan_gen(y), expected_f);

			volatile double boundary = 0x1p+22;
			volatile float largest	 = std::numeric_limits<float>::max();
			EXPECT_EQ(tan_gen(boundary), mode == FE_TONEAREST || mode == FE_UPWARD ? 0x1.1994642ff9e2ap+2 : 0x1.1994642ff9e29p+2);
			EXPECT_EQ(tan_gen(largest), mode == FE_DOWNWARD ? -0x1.393d96p-1F : -0x1.393d94p-1F);

			volatile float a = 0x1.0088bcp+52F;
			volatile float b = 0x1.6a0b76p+102F;
			EXPECT_EQ(tan_gen(a), mode == FE_UPWARD ? 0x1.ca1ed2p+0F : 0x1.ca1edp+0F);
			EXPECT_EQ(tan_gen(-a), mode == FE_DOWNWARD ? -0x1.ca1ed2p+0F : -0x1.ca1edp+0F);
			EXPECT_EQ(tan_gen(b), mode == FE_DOWNWARD ? -0x1.e42a2p+0F : -0x1.e42a1ep+0F);
			EXPECT_EQ(tan_gen(-b), mode == FE_UPWARD ? 0x1.e42a2p+0F : 0x1.e42a1ep+0F);

			volatile float near_representable = 0x1.ada6aap+27F;
			EXPECT_EQ(tan_gen(near_representable), mode == FE_UPWARD ? 0x1.e80306p-3F : 0x1.e80304p-3F);
			EXPECT_EQ(tan_gen(-near_representable), mode == FE_DOWNWARD ? -0x1.e80306p-3F : -0x1.e80304p-3F);
		});
}

TEST(CcmathTrigKernelRegression, TangentSpecialValues)
{
	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());
	const auto check_type = [](auto cutoff, int mode)
	{
		using T	   = decltype(cutoff);
		using Bits = ccm::_internal::support::fp::FPBits<T>;
		using ccm::_internal::types::Sign;
		const auto check = [](Bits input, Bits expected, int error, int exceptions)
		{
			using namespace ccm::_internal::support::fenv;
			using Word	  = typename Bits::storage_type;
			using Operand = std::conditional_t<std::is_integral_v<Word>, Word, T>;
			constexpr int prior_exceptions[]{0, FE_DIVBYZERO};

			for (const int prior : prior_exceptions)
			{
				ASSERT_TRUE(ccm::test::ClearFenvExceptions());
				ASSERT_EQ(std::feraiseexcept(prior), 0);
				const int saved = errno;
				errno			= EILSEQ;

				volatile auto raw = ccm::_internal::support::bit_cast<Operand>(input.uintval());
				const T x		  = Bits(raw).get_val();
				const Bits actual(ccm::_internal::gen::tan_gen(x));
				const int observed = errno;
				errno			   = saved;
				const int flags	   = ccm::test::CurrentFenvExceptions();
				auto target		   = expected;
				if constexpr (ccm::_internal::support::fp::has_excess_precision<T>)
				{
					// A load in the caller can turn a signaling NaN into a quiet NaN on x87.
					const Bits passed(ccm::_internal::support::bit_cast<Word>(x));
					if (input.is_signaling_nan() && passed.is_quiet_nan())
					{
						target = Bits(input.uintval() | Bits::quiet_nan().uintval());
						EXPECT_EQ(passed.uintval(), target.uintval());
					}
				}

				EXPECT_EQ(actual.uintval(), target.uintval());
				const bool reports_errno = (ccm_math_err_handling() & get_mode(ccm_math_err_mode::eErrno)) != 0;
				EXPECT_EQ(observed, reports_errno && error != 0 ? error : EILSEQ);
				if constexpr ((ccm_math_err_handling() & get_mode(ccm_math_err_mode::eErrnoExcept)) != 0)
				{
					constexpr int ieee_exceptions = FE_INVALID | FE_DIVBYZERO | FE_OVERFLOW | FE_UNDERFLOW | FE_INEXACT;
					EXPECT_EQ(flags & ieee_exceptions, exceptions | prior);
				}
			}
		};

		for (const auto sign : {Sign::POS, Sign::NEG})
		{
			const bool away = mode == (sign.is_neg() ? FE_DOWNWARD : FE_UPWARD);
			const auto nan	= Bits::quiet_nan(sign, 0x123);
			check(Bits::zero(sign), Bits::zero(sign), 0, 0);
			check(nan, nan, 0, 0);
#ifdef CCM_CONFIG_DETERMINISTIC
			check(Bits::signaling_nan(sign, 0x123), nan, 0, FE_INVALID);
#else
			check(Bits::signaling_nan(sign, 0x123), Bits::quiet_nan(), 0, FE_INVALID);
#endif
			check(Bits::inf(sign), Bits::quiet_nan(), EDOM, FE_INVALID);

			if constexpr (std::is_same_v<T, double>)
			{
				const auto signed_bits = [sign](double x)
				{
					return Bits(sign.is_neg() ? -x : x);
				};

				check(signed_bits(0x1p-967), signed_bits(away ? 0x1.0000000000001p-967 : 0x1p-967), 0, FE_INEXACT); // Cubic term underflows.
				check(signed_bits(0x1.20000ffffffe6p-2), signed_bits(away ? 0x1.27d79c9699fbp-2 : 0x1.27d79c9699fafp-2), 0, FE_INEXACT); // Below midpoint.
				check(signed_bits(0.5), signed_bits(away ? 0x1.17b4f5bf3474bp-1 : 0x1.17b4f5bf3474ap-1), 0, FE_INEXACT);
				check(signed_bits(0x1.921fb54442d18p-1), signed_bits(away ? 1.0 : 0x1.fffffffffffffp-1), 0, FE_INEXACT); // Nearest double to pi/4.
				check(signed_bits(0x1.fffffffffffffp-7), signed_bits(away ? 0x1.0005557778549p-6 : 0x1.0005557778548p-6), 0, FE_INEXACT); // Just below 1/64.
				check(signed_bits(0x1.87fffffffffffp-1), signed_bits(away ? 0x1.ec24707bf6686p-1 : 0x1.ec24707bf6685p-1), 0, FE_INEXACT); // Just below 49/64.
				check(signed_bits(0x1.88p-1), signed_bits(away ? 0x1.ec24707bf6688p-1 : 0x1.ec24707bf6687p-1), 0, FE_INEXACT); // Table center at 49/64.
				check(signed_bits(0x1.8800000000001p-1), signed_bits(away ? 0x1.ec24707bf668ap-1 : 0x1.ec24707bf6689p-1), 0, FE_INEXACT); // Just above 49/64.

				const bool upper = away || mode == FE_TONEAREST;
				check(signed_bits(0x1p-6), signed_bits(upper ? 0x1.0005557778549p-6 : 0x1.0005557778548p-6), 0, FE_INEXACT); // Table center at 1/64.
				check(signed_bits(0x1.0000000000001p-6), signed_bits(upper ? 0x1.000555777854ap-6 : 0x1.0005557778549p-6), 0, FE_INEXACT); // Just above 1/64.
				check(signed_bits(0x1.fffffffffffffp-12), signed_bits(upper ? 0x1.0000015555577p-11 : 0x1.0000015555576p-11), 0, FE_INEXACT); // Below 1/2048.
			}

			for (const auto tiny : {Bits::min_subnormal(sign), Bits::max_subnormal(sign), Bits::min_normal(sign), Bits(sign.is_neg() ? -cutoff : cutoff)})
			{
				const bool subnormal = tiny.is_subnormal();
				check(tiny, away ? tiny.step_magnitude(true) : tiny, subnormal ? ERANGE : 0, FE_INEXACT | (subnormal ? FE_UNDERFLOW : 0));
			}
		}
	};

	for (int mode : ccm::test::kCcmathRoundingModes)
	{
		SCOPED_TRACE(ccm::test::RoundingModeName(mode));
		const ccm::test::ScopedRoundingMode rounding(mode);
		ASSERT_TRUE(rounding.active());
		check_type(0x1p-13F, mode);
		check_type(0x1p-27, mode);
		check_type(0x1p-60L, mode);
	}
}

TEST(CcmathTrigKernelRegression, Atan2TinyRatios)
{
	ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());
	const auto check_type = [](auto scale, int mode)
	{
		using T				= decltype(scale);
		using Bits			= ccm::_internal::support::fp::FPBits<T>;
		constexpr T minimum = std::numeric_limits<T>::min();
		for (const auto sign : {ccm::_internal::types::Sign::POS, ccm::_internal::types::Sign::NEG})
		{
			const bool away	 = mode == (sign.is_neg() ? FE_DOWNWARD : FE_UPWARD);
			const auto check = [sign](T numerator, T denominator, typename Bits::storage_type magnitude)
			{
				volatile T y = sign.is_neg() ? -numerator : numerator;
				volatile T x = denominator;
				EXPECT_EQ(Bits(ccm::atan2(y, x)).uintval(), Bits::zero(sign).uintval() | magnitude);
			};

			check(minimum, scale * T{1.5}, away ? 2U : 1U);
			check(minimum, scale * 2, away || mode == FE_TONEAREST ? 1U : 0U);
			check(minimum * T{1.5}, scale * 2, away ? 2U : 1U);
			check(minimum, scale * 8, away ? 1U : 0U);
			check(std::numeric_limits<T>::denorm_min(), T{1}, away || mode == FE_TONEAREST ? 1U : 0U);
			check(minimum, T{1}, away || mode == FE_TONEAREST ? Bits::min_normal().uintval() : Bits::max_subnormal().uintval());

			const T power	 = T{0x1p-4} / scale;
			const T previous = power - power * std::numeric_limits<T>::epsilon() / 2;
			check(power, T{1}, Bits(away || mode == FE_TONEAREST ? power : previous).uintval());

			const Bits exact(T{0x1.4p-4} / scale);
			check(T{0x1.18p-3} / scale, T{1.75}, away || mode == FE_TONEAREST ? exact.uintval() : exact.uintval() - 1);
		}
	};

	for (int mode : ccm::test::kCcmathRoundingModes)
	{
		SCOPED_TRACE(ccm::test::RoundingModeName(mode));
		const ccm::test::ScopedRoundingMode rounding(mode);
		ASSERT_TRUE(rounding.active());
		check_type(0x1p22F, mode);
		check_type(0x1p51, mode);
		check_type(0.5L / std::numeric_limits<long double>::epsilon(), mode);
	}
}

TEST(CcmathTrigKernelRegression, DoubleWithinContract)
{
	volatile std::uint64_t input[]{0x3ff8000000000000ULL, 0x4170000000000000ULL, 0x430c6bf526340000ULL, 0x7feffffc57ca82aeULL, 0x419d6f3454000000ULL};

	// {arg_bits, golden_bits} from MPFR. sin(1.5) was float-grade. The large args collapsed.
	EXPECT_LE(d_ulp(ccm::_internal::gen::sin_gen<double>(d_from(input[0])), d_from(0x3fefeb7a9b2c6d8bULL)), 4); // sin(1.5)
	EXPECT_LE(d_ulp(ccm::_internal::gen::sin_gen<double>(d_from(input[1])), d_from(0xbfe8f22f8433d6eeULL)), 4); // sin(2^24)
	EXPECT_LE(d_ulp(ccm::_internal::gen::sin_gen<double>(d_from(input[2])), d_from(0x3feb76f88136cebaULL)), 4); // sin(1e15)
	EXPECT_LE(d_ulp(ccm::_internal::gen::sin_gen<double>(d_from(input[3])), d_from(0x3febee37b4bf8bb2ULL)), 4); // sin(~1.8e308)
	EXPECT_LE(d_ulp(ccm::_internal::gen::cos_gen<double>(d_from(input[4])), d_from(0x3fc1f4077c91589fULL)), 4); // cos(123456789)
}

TEST(CcmathTrigKernelRegression, FloatWithinContract)
{
	volatile std::uint32_t input[]{0x4b800000U, 0x60ad78ecU, 0x494cccc6U};
	EXPECT_LE(f_ulp(ccm::_internal::gen::sin_gen<float>(f_from(input[0])), f_from(0xbf47917cU)), 4);	   // sin(2^24)
	EXPECT_LE(f_ulp(ccm::_internal::gen::cos_gen<float>(f_from(input[1])), f_from(0x3f411723U)), 4);	   // cos(1e20)
	EXPECT_LE(f_ulp(ccm::_internal::gen::sin_gen<float>(f_from(input[2])), f_from(0xbf7cc946U)), 4);	   // sin(838860.4)
	EXPECT_LE(f_ulp(ccm::_internal::impl::atan_impl<float>(f_from(0x3f210625U)), f_from(0x3f0fbc89U)), 4); // atan(0.629)
}

#if defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT80)
TEST(CcmathTrigKernelRegression, AsinLongDoubleEndpointReduction)
{
	using ccm::_internal::impl::asin_impl;
	constexpr long double x = -0xd.6bc1cc8a96ed82ap-4L;
	constexpr long double y = -0xd.746efbcb105155cp-4L;
	static_assert(asin_impl(x) == -0xf.ebe34c9609ab5d8p-4L);
	static_assert(asin_impl(y) == -0xf.fbdf772e3d49baap-4L);

	volatile long double input[]{x, y};
	EXPECT_EQ(asin_impl(input[0]), -0xf.ebe34c9609ab5d8p-4L);
	EXPECT_EQ(asin_impl(input[1]), -0xf.fbdf772e3d49baap-4L);
}
#endif

TEST(CcmathTrigKernelRegression, AsinTinyArgument)
{
	// The tiny-|x| fast path used the wrong cubic sign (returned x - x^3/6 instead of x + x^3/6).
	EXPECT_LE(d_ulp(ccm::_internal::impl::asin_impl<double>(d_from(0x3f0f75104d551d69ULL)), d_from(0x3f0f75104da62dffULL)), 4); // asin(6e-5)
	EXPECT_EQ(d_bits(ccm::_internal::impl::asin_impl<double>(d_from(0x3ddb7cdfd9d7bdbbULL))), 0x3ddb7cdfd9d7bdbbULL);			// asin(1e-10) = x

	// asin(x) must exceed x for small x > 0.
	EXPECT_GT(ccm::_internal::impl::asin_impl<double>(6e-5), 6e-5);
}

TEST(CcmathTrigKernelRegression, SignOfZero)
{
	EXPECT_EQ(d_bits(ccm::_internal::gen::sin_gen<double>(-0.0)), 0x8000000000000000ULL); // sin(-0) = -0
	EXPECT_EQ(d_bits(ccm::_internal::gen::sin_gen<double>(0.0)), 0x0ULL);				  // sin(+0) = +0
	EXPECT_EQ(ccm::_internal::gen::cos_gen<double>(-0.0), 1.0);							  // cos(-0) = 1
	EXPECT_EQ(d_bits(ccm::_internal::gen::tan_gen<double>(-0.0)), 0x8000000000000000ULL); // tan(-0) = -0
	EXPECT_EQ(f_bits(ccm::_internal::gen::sin_gen<float>(-0.0F)), 0x80000000U);
	EXPECT_EQ(ccm::_internal::gen::cos_gen<float>(-0.0F), 1.0F);
}

TEST(CcmathTrigKernelRegression, ExactEndpointAndExtremeRatios)
{
	ccm::test::ForEachRoundingMode(
		[](int)
		{
			volatile long double one = 1.0L;
			const auto result		 = ccm::acos(one);
			EXPECT_EQ(result, 0.0L);
			EXPECT_FALSE(ccm::_internal::support::fp::FPBits<long double>(result).is_neg());
			volatile double big	 = std::numeric_limits<double>::max();
			volatile double tiny = std::numeric_limits<double>::min();
			std::feclearexcept(FE_ALL_EXCEPT);
			EXPECT_EQ(ccm::atan2(big, tiny), ccm::numbers::pi_v<double> / 2);
			EXPECT_EQ(ccm::atan2(tiny, -big), ccm::numbers::pi_v<double>);
			EXPECT_EQ(std::fetestexcept(FE_OVERFLOW | FE_UNDERFLOW | FE_INVALID), 0);
		});
}

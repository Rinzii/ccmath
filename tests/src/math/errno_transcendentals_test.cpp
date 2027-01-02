/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "ccmath/__internal/config/errno_constants.hpp"
#include "ccmath/math/compare/isnan.hpp"
#include "ccmath/math/compare/signbit.hpp"
#include "ccmath/math/expo.hpp"
#include "ccmath/math/misc/gamma.hpp"
#include "ccmath/math/misc/lgamma.hpp"
#include "ccmath/math/trig.hpp"

#include <gtest/gtest.h>

#include <cfloat>
#include <limits>

namespace
{
#ifdef CCMATH_HAS_PERMISSIVE_ERRNO_CONSTANTS
	constexpr bool permissive = true;
#else
	constexpr bool permissive = false;
#endif

	template <typename T, typename U>
	constexpr bool matches(T actual, U expected)
	{
		if (expected == U(0))
		{
			return actual == T(0) && ccm::signbit(actual) == ccm::signbit(expected);
		}

		return ccm::isnan(expected) ? ccm::isnan(actual) : actual == expected;
	}

	// The first overload checks both eligibility and the special value returned.
	template <auto Fn, const auto & Input, const auto & Expected, bool Match = matches(Fn(Input), Expected)>
	constexpr bool constant_result(int)
	{
		static_assert(Match);
		return true;
	}

	template <auto Fn, const auto & Input, const auto & Expected>
	constexpr bool constant_result(...)
	{
		return false;
	}

	constexpr double infinity	  = std::numeric_limits<double>::infinity();
	constexpr double neg_infinity = -infinity;
	constexpr double nan_result	  = std::numeric_limits<double>::quiet_NaN();
	constexpr double max_double	  = std::numeric_limits<double>::max();
	constexpr float denorm_min_f  = std::numeric_limits<float>::denorm_min();

	constexpr int constant_rounding = ccm::_internal::support::fenv::constant_eval_rounding_mode();
	constexpr double overflow		= constant_rounding == CCM_FE_DOWNWARD || constant_rounding == CCM_FE_TOWARDZERO ? max_double : infinity;
	constexpr double exp_underflow	= constant_rounding == CCM_FE_UPWARD ? std::numeric_limits<double>::denorm_min() : 0.0;

	constexpr float inward	= constant_rounding == CCM_FE_DOWNWARD || constant_rounding == CCM_FE_TOWARDZERO ? 0.0F : denorm_min_f;
	constexpr float outward = constant_rounding == CCM_FE_UPWARD ? 2 * denorm_min_f : denorm_min_f;

	constexpr double large = 1024.0, underflow_input = -2048.0, neg_zero = -0.0, minus_two = -2.0, large_neg_int = -0x1p40;
	constexpr float tiny_exponent = -148.5F, minus_one = -1.0F, zero = 0.0F;
	constexpr int negative_integer	   = -2;
	constexpr float gamma_tiny		   = -100.5F;
	constexpr float negative_underflow = constant_rounding == CCM_FE_DOWNWARD ? -denorm_min_f : -0.0F;
	constexpr long double outside	   = 1.0L + std::numeric_limits<long double>::epsilon();

	constexpr double logaddexp_with_zero(double x)
	{
		return ccm::logaddexp(0.0, x);
	}
} // namespace

TEST(CcmathConstexprErrno, TranscendentalDomainPolesAndRange)
{
	static_assert(constant_result<ccm::exp<double>, large, overflow>(0) == permissive);
	static_assert(constant_result<ccm::exp<double>, underflow_input, exp_underflow>(0) == permissive);
	static_assert(constant_result<ccm::exp2<double>, large, overflow>(0) == permissive);
	static_assert(constant_result<ccm::exp2f, tiny_exponent, denorm_min_f>(0) == permissive);
	static_assert(constant_result<ccm::expm1<double>, large, overflow>(0) == permissive);
	static_assert(constant_result<ccm::log<double>, neg_zero, neg_infinity>(0) == permissive);
	static_assert(constant_result<ccm::log10<int>, negative_integer, nan_result>(0) == permissive);
	static_assert(constant_result<ccm::log1pf, minus_one, neg_infinity>(0) == permissive);
	static_assert(constant_result<logaddexp_with_zero, underflow_input, exp_underflow>(0) == permissive);
	static_assert(ccm::logaddexp(1.0, underflow_input) == (constant_rounding == CCM_FE_UPWARD ? 0x1.0000000000001p0 : 1.0));
	static_assert(constant_result<ccm::sin<double>, infinity, nan_result>(0) == permissive);
	static_assert(constant_result<ccm::tan<double>, neg_infinity, nan_result>(0) == permissive);
	static_assert(constant_result<ccm::asinl, outside, nan_result>(0) == permissive);
	static_assert(constant_result<ccm::gamma<double>, large_neg_int, nan_result>(0) == permissive);
	static_assert(constant_result<ccm::tgammaf, zero, infinity>(0) == permissive);
	static_assert(constant_result<ccm::lgamma<double>, minus_two, infinity>(0) == permissive);
	static_assert(constant_result<ccm::lgamma<double>, max_double, overflow>(0) == permissive);
	static_assert(constant_result<ccm::expm1f, denorm_min_f, outward>(0) == permissive);
	static_assert(constant_result<ccm::log1pf, denorm_min_f, inward>(0) == permissive);
	static_assert(constant_result<ccm::sinf, denorm_min_f, inward>(0) == permissive);
	static_assert(constant_result<ccm::asinf, denorm_min_f, outward>(0) == permissive);
	static_assert(constant_result<ccm::tgammaf, gamma_tiny, negative_underflow>(0) == permissive);
	static_assert(ccm::exp2f(-149.0F) == denorm_min_f);
	constexpr int min_power = std::numeric_limits<long double>::min_exponent - std::numeric_limits<long double>::digits;
	static_assert(ccm::exp2l(min_power) == std::numeric_limits<long double>::denorm_min());
	static_assert(ccm::exp(-infinity) == 0.0);
	static_assert(ccm::expm1(-740.0) == (constant_rounding == CCM_FE_UPWARD || constant_rounding == CCM_FE_TOWARDZERO ? -0x1.fffffffffffffp-1 : -1.0));
	static_assert(ccm::log(1) == 0.0);
	static_assert(ccm::acos(1) == 0.0);
	static_assert(ccm::tgamma(3) == 2.0);
	static_assert(ccm::tgamma(0x1.573fae561f647p7) <= max_double);
	static_assert(ccm::lgamma(0x1.754d9278b51a7p1014) <= max_double);
	static_assert(ccm::lgamma(-infinity) == infinity);
}

#if LDBL_MAX_EXP > DBL_MAX_EXP
namespace
{
	constexpr long double min_subnormal = std::numeric_limits<long double>::denorm_min();
	constexpr long double deep_negative = -20000.0L, deep_positive = 20000.0L, negative_half = -1800.5L;
	#if LDBL_MANT_DIG == 64
	constexpr long double last_gamma = 0x6.db8c603359a97108p+8L, first_gamma_overflow = 0x6.db8c603359a9711p+8L;
	#elif LDBL_MANT_DIG == 113
	constexpr long double last_gamma = 0x6.db8c603359a971081bc4a2e9dfdp+8L, first_gamma_overflow = 0x6.db8c603359a971081bc4a2e9dfd4p+8L;
	#endif
	constexpr long double wide_underflow		  = constant_rounding == CCM_FE_UPWARD ? min_subnormal : 0.0L;
	constexpr long double wide_negative_underflow = constant_rounding == CCM_FE_DOWNWARD ? -min_subnormal : -0.0L;
	constexpr long double wide_overflow =
		constant_rounding == CCM_FE_DOWNWARD || constant_rounding == CCM_FE_TOWARDZERO ? LDBL_MAX : std::numeric_limits<long double>::infinity();

	constexpr long double angle_with_unit_x(long double y)
	{
		return ccm::atan2l(y, 1.0L);
	}
} // namespace

TEST(CcmathConstexprErrno, WiderLongDoubleRange)
{
	// The magnitude intervals enclose the 256-bit MPFR results.
	constexpr auto exp_small = ccm::expl(-720.0L);
	constexpr auto exp_large = ccm::expl(720.0L);
	static_assert(exp_small > 0x2.64ed37p-1040L && exp_small < 0x2.64ed38p-1040L);
	static_assert(exp_large > 0x6.aec4ebp+1036L && exp_large < 0x6.aec4ecp+1036L);
	static_assert(ccm::expm1l(720.0L) > 0x6.aec4ebp+1036L && ccm::expm1l(720.0L) < 0x6.aec4ecp+1036L);
	static_assert(ccm::expm1l(0x1p-1030L) == 0x1p-1030L);
	static_assert(ccm::expm1l(-0x1p-1090L) == -0x1p-1090L);
	static_assert(ccm::atan2l(0x1p-1090L, 1.0L) == 0x1p-1090L);
	static_assert(ccm::atan2l(-0x1p-1030L, 0x1p60L) == -0x1p-1090L);
	constexpr auto positive_gamma = ccm::tgammal(-175.5L);
	constexpr auto negative_gamma = ccm::tgammal(-176.5L);
	static_assert(positive_gamma > 0x2.9a7eep-1060L && positive_gamma < 0x2.9a7efp-1060L);
	static_assert(negative_gamma < -0x3.c6b3bp-1068L && negative_gamma > -0x3.c6b3cp-1068L);
	static_assert(ccm::tgammal(180.0L) > 0x5.628da9p+1084L && ccm::tgammal(180.0L) < 0x5.628daap+1084L);
	static_assert(ccm::tgammal(0x1p-1090L) == 0x1p1090L);
	static_assert(ccm::tgammal(1100.5L) > 0xf.c1479p+9524L && ccm::tgammal(1100.5L) < 0xf.c147ap+9524L);
	static_assert(ccm::tgammal(-1100.5L) < -0xb.dfeap-9540L && ccm::tgammal(-1100.5L) > -0xb.dfebp-9540L);
	#if LDBL_MANT_DIG == 64 || LDBL_MANT_DIG == 113
	static_assert(ccm::tgammal(last_gamma) > LDBL_MAX * 0.999999L && ccm::tgammal(last_gamma) <= LDBL_MAX);
	static_assert(constant_result<ccm::tgammal, first_gamma_overflow, wide_overflow>(0) == permissive);
	#endif
	static_assert(constant_result<ccm::expl, deep_negative, wide_underflow>(0) == permissive);
	static_assert(constant_result<ccm::expm1l, deep_positive, wide_overflow>(0) == permissive);
	static_assert(constant_result<ccm::expm1l, min_subnormal, min_subnormal>(0) == permissive);
	static_assert(constant_result<angle_with_unit_x, min_subnormal, min_subnormal>(0) == permissive);
	static_assert(constant_result<ccm::tgammal, negative_half, wide_negative_underflow>(0) == permissive);
	static_assert(constant_result<ccm::tgammal, min_subnormal, wide_overflow>(0) == permissive);
}
#endif

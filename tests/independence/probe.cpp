// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "surface.hpp"

#include <limits>
#include <type_traits>

#if !defined(CCM_CONFIG_FREESTANDING)
	#include <cerrno>
	#include <cfenv>
	#include <cstddef>
	#include <cstdio>
#endif

#if defined(CCM_CONFIG_DISABLE_RUNTIME_SIMD) && !defined(CCM_CONFIG_DETERMINISTIC) && !defined(CCM_CONFIG_FREESTANDING)
	#ifdef CCMATH_HAS_SCALAR_X87
		#pragma message("CCM_X87_REDUCTIONS")

extern "C" long double ccm_check_x87_sqrt(long double x)
{
	return ccm::sqrt(x);
}

extern "C" long double ccm_check_x87_fmod(long double x, long double y)
{
	return ccm::fmod(x, y);
}

extern "C" long double ccm_check_x87_remainder(long double x, long double y)
{
	return ccm::remainder(x, y);
}
	#endif
	#if defined(__SSE2__) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2) || (defined(_M_X64) && !defined(_M_ARM64EC))
extern "C" float ccm_check_x86_sqrt_f(float x)
{
	return ccm::sqrt(x);
}

extern "C" double ccm_check_x86_sqrt_d(double x)
{
	return ccm::sqrt(x);
}
	#elif (defined(__aarch64__) && defined(__ARM_NEON)) || (defined(_M_ARM64) && !defined(_M_ARM64EC))
extern "C" float ccm_check_arm_sqrt_f(float x)
{
	return ccm::sqrt(x);
}

extern "C" double ccm_check_arm_sqrt_d(double x)
{
	return ccm::sqrt(x);
}
	#endif
#endif

namespace
{
	template <typename T>
	constexpr bool array_reduction(T x, T y)
	{
		T left[9]{}, right[9]{}, out[9]{};
		int bits[9]{};

		for (unsigned i = 0; i < 9; ++i)
		{
			left[i]	 = (i & 1U) ? -x : x;
			right[i] = y;
		}

		ccm::ext::batch::fmod(left, right, out, 9);

		for (unsigned i = 0; i < 9; ++i)
		{
			if (out[i] != ((i & 1U) ? T(-1) : T(1)))
			{
				return false;
			}
		}

		ccm::ext::batch::remainder(left, right, out, 9);

		for (unsigned i = 0; i < 9; ++i)
		{
			if (out[i] != ((i & 1U) ? T(1) : T(-1)))
			{
				return false;
			}
		}

		ccm::ext::batch::remquo(left, right, right, bits, 9);

		for (unsigned i = 0; i < 9; ++i)
		{
			if (out[i] != right[i] || bits[i] != ((i & 1U) ? -4 : 4))
			{
				return false;
			}
		}

		return true;
	}

	template <typename T>
	constexpr bool array_sqrt(T x)
	{
		T data[13]{x, x, x, x, x, x, x, x, x, x, x, x, x};
		ccm::ext::batch::sqrt(data, data, 13);

		for (T r : data)
		{
			if (r != T(3))
			{
				return false;
			}
		}

		return true;
	}

	static_assert(array_sqrt(9.f) && array_sqrt(9.) && array_sqrt(9.L));
	static_assert(array_reduction(7.f, 2.f));
	static_assert(array_reduction(7., 2.));
	static_assert(array_reduction(7.L, 2.L));

	template <typename T>
	constexpr bool constants()
	{
		constexpr T z = T(0);
		constexpr T a = T(1);
		constexpr T b = T(2);
		T whole{};
		int exponent = 0;
		int q		 = 0;
		return ccm::abs(-a) == a && ccm::fabs(-a) == a && ccm::fdim(a, b) == z && ccm::fma(b, b, -b) == b && ccm::min(a, b) == a && ccm::max(a, b) == b &&
			   ccm::fmin(a, b) == a && ccm::fmax(a, b) == b && ccm::fmod(b, a) == z && ccm::remainder(b, a) == z && ccm::remquo(b, a, &q) == z && q == 2 &&
			   ccm::isfinite(z) && !ccm::isinf(z) && ccm::isnormal(a) && !ccm::isnan(a) && ccm::signbit(-a) && ccm::isgreater(b, a) &&
			   ccm::isgreaterequal(b, b) && ccm::isless(a, b) && ccm::islessequal(a, a) && ccm::islessgreater(a, b) && !ccm::isunordered(a, b) &&
			   ccm::fpclassify(a) != ccm::fpclassify(z) && ccm::exp(z) == a && ccm::exp2(a) == b && ccm::expm1(z) == z && ccm::log(a) == z &&
			   ccm::log2(b) == a && ccm::log10(a) == z && ccm::log1p(z) == z && ccm::copysign(b, -a) == -b && ccm::frexp(b, &exponent) == T(0.5) &&
			   exponent == 2 && ccm::ilogb(b) == 1 && ccm::ldexp(a, 1) == b && ccm::logb(b) == a && ccm::modf(a, &whole) == z && whole == a &&
			   ccm::nextafter(a, b) == ccm::nextup(a) && ccm::nexttoward(a, 0.0L) == ccm::nextdown(a) && ccm::scalbn(a, 1) == b && ccm::scalbln(a, 1L) == b &&
			   ccm::acosh(a) == z && ccm::asinh(z) == z && ccm::atanh(z) == z && ccm::cosh(z) == a && ccm::sinh(z) == z && ccm::tanh(z) == z &&
			   ccm::erf(z) == z && ccm::erfc(z) == a && ccm::gamma(b) == a && ccm::tgamma(b) == a && ccm::lgamma(b) == z && ccm::lerp(a, b, a) == b &&
			   ccm::ceil(a) == a && ccm::floor(a) == a && ccm::nearbyint(a) == a && ccm::rint(a) == a && ccm::round(a) == a && ccm::trunc(a) == a &&
			   ccm::cbrt(a) == a && ccm::hypot(z, b) == b && ccm::pow(b, b) == T(4) && ccm::sqrt(b * b) == b && ccm::acos(a) == z && ccm::asin(z) == z &&
			   ccm::atan(z) == z && ccm::atan2(z, a) == z && ccm::cos(z) == a && ccm::sin(z) == z && ccm::tan(z) == z;
	}

	static_assert(constants<float>());
	static_assert(constants<double>());
	static_assert(constants<long double>());
	static_assert(ccm::isnan(ccm::nan("")) && ccm::isnan(ccm::nanf("")) && ccm::isnan(ccm::nanl("")));

	template <typename T>
	constexpr bool aliases(T zero, T one, T two)
	{
		constexpr T four = T(4);
		int exponent	 = 0;
		int q			 = 0;
		T whole{};

#define CCM_CHECK_ALIAS(name, expected, ...)                                                                                                                   \
	if constexpr (std::is_same_v<T, float>)                                                                                                                    \
	{                                                                                                                                                          \
		if (ccm::name##f(__VA_ARGS__) != (expected))                                                                                                           \
		{                                                                                                                                                      \
			return false;                                                                                                                                      \
		}                                                                                                                                                      \
	}                                                                                                                                                          \
	else if (ccm::name##l(__VA_ARGS__) != (expected))                                                                                                          \
	{                                                                                                                                                          \
		return false;                                                                                                                                          \
	}

		CCM_CHECK_ALIAS(acos, zero, one);
		CCM_CHECK_ALIAS(acosh, zero, one);
		CCM_CHECK_ALIAS(asin, zero, zero);
		CCM_CHECK_ALIAS(asinh, zero, zero);
		CCM_CHECK_ALIAS(atan, zero, zero);
		CCM_CHECK_ALIAS(atan2, zero, zero, one);
		CCM_CHECK_ALIAS(atanh, zero, zero);
		CCM_CHECK_ALIAS(cbrt, one, one);
		CCM_CHECK_ALIAS(ceil, one, one);
		CCM_CHECK_ALIAS(copysign, one, -one, two);
		CCM_CHECK_ALIAS(cos, one, zero);
		CCM_CHECK_ALIAS(cosh, one, zero);
		CCM_CHECK_ALIAS(exp, one, zero);
		CCM_CHECK_ALIAS(exp2, one, zero);
		CCM_CHECK_ALIAS(expm1, zero, zero);
		CCM_CHECK_ALIAS(fabs, one, one);
		CCM_CHECK_ALIAS(fdim, one, two, one);
		CCM_CHECK_ALIAS(floor, one, one);
		CCM_CHECK_ALIAS(fma, two, one, one, one);
		CCM_CHECK_ALIAS(fmax, two, one, two);
		CCM_CHECK_ALIAS(fmod, zero, two, one);
		CCM_CHECK_ALIAS(frexp, one / two, two, &exponent);
		CCM_CHECK_ALIAS(hypot, two, two, zero);
		CCM_CHECK_ALIAS(ilogb, 0, one);
		CCM_CHECK_ALIAS(ldexp, two, one, 1);
		CCM_CHECK_ALIAS(erf, zero, zero);
		CCM_CHECK_ALIAS(erfc, one, zero);
		CCM_CHECK_ALIAS(lgamma, zero, one);
		CCM_CHECK_ALIAS(log, zero, one);
		CCM_CHECK_ALIAS(log10, zero, one);
		CCM_CHECK_ALIAS(log1p, zero, zero);
		CCM_CHECK_ALIAS(log2, zero, one);
		CCM_CHECK_ALIAS(logb, zero, one);
		CCM_CHECK_ALIAS(modf, zero, one, &whole);
		CCM_CHECK_ALIAS(nearbyint, one, one);
		CCM_CHECK_ALIAS(nextafter, ccm::nextup(one), one, two);
		CCM_CHECK_ALIAS(nextdown, ccm::nextafter(one, zero), one);
		CCM_CHECK_ALIAS(nexttoward, ccm::nextdown(one), one, 0.0L);
		CCM_CHECK_ALIAS(nextup, ccm::nextafter(one, two), one);
		CCM_CHECK_ALIAS(pow, four, two, two);
		CCM_CHECK_ALIAS(remainder, zero, two, one);
		CCM_CHECK_ALIAS(remquo, zero, two, one, &q);
		CCM_CHECK_ALIAS(rint, one, one);
		CCM_CHECK_ALIAS(round, one, one);
		CCM_CHECK_ALIAS(scalbln, two, one, 1L);
		CCM_CHECK_ALIAS(scalbn, two, one, 1);
		CCM_CHECK_ALIAS(sin, zero, zero);
		CCM_CHECK_ALIAS(sinh, zero, zero);
		CCM_CHECK_ALIAS(sqrt, one, one);
		CCM_CHECK_ALIAS(tan, zero, zero);
		CCM_CHECK_ALIAS(tanh, zero, zero);
		CCM_CHECK_ALIAS(tgamma, one, one);
		CCM_CHECK_ALIAS(trunc, one, one);
#undef CCM_CHECK_ALIAS
		return q == 2 && exponent == 2 && whole == one;
	}

	constexpr bool integer_functions(int value)
	{
		return ccm::labs(-value) == 3 && ccm::llabs(-value) == 3 && ccm::ext::abs_diff(value, 1) == 2 && ccm::ext::align_up<int, 4>(value) == 4 &&
			   ccm::ext::align_down<int, 4>(value) == 0 && ccm::ext::align<int, 4, ccm::ext::AR::Direction::eUp>(value) == 4 &&
			   ccm::ext::ceil_div(value, 2) == 2 && !ccm::ext::is_power_of_two(value) && ccm::ext::ispow2(value + 1);
	}

	static_assert(integer_functions(3));
	static_assert(aliases(0.0F, 1.0F, 2.0F));
	static_assert(aliases(0.0L, 1.0L, 2.0L));

	template <typename T>
	bool exercise()
	{
		volatile T first  = T(0.5);
		volatile T second = T(2);
		volatile T third  = T(0.25);
		const T x		  = first;
		const T y		  = second;
		const T z		  = third;
		int exponent	  = 0;
		int quotient	  = 0;
		T whole{};
		bool passed		  = true;
		unsigned sample	  = 0;
		const auto output = [&passed, &sample](T value, T expected, int ulps = 0)
		{
			++sample;
			volatile T observed = value;
			T lo				= expected;
			T hi				= expected;

			for (int i = 0; i < ulps; ++i)
			{
				lo = ccm::nextdown(lo);
				hi = ccm::nextup(hi);
			}

			if (!(observed >= lo && observed <= hi))
			{
#if !defined(CCM_CONFIG_FREESTANDING)
				std::fprintf(stderr,
							 "sample=%u p=%d result=%La expected=%La tolerance=%d ulps\n",
							 sample,
							 std::numeric_limits<T>::digits,
							 static_cast<long double>(observed),
							 static_cast<long double>(expected),
							 ulps);
#endif
				passed = false;
			}
		};

		// We used MPFR at 320 bits for the non-dyadic reference values.
		constexpr T eps = std::numeric_limits<T>::epsilon();
		output(ccm::abs(x), static_cast<T>(0.5));
		output(ccm::fabs(x), static_cast<T>(0.5));
		output(ccm::fdim(x, y), static_cast<T>(0));
		output(ccm::min(x, y), static_cast<T>(0.5));
		output(ccm::max(x, y), static_cast<T>(2));
		output(ccm::fmin(x, y), static_cast<T>(0.5));
		output(ccm::fmax(x, y), static_cast<T>(2));
		output(ccm::fma(x, y, z), static_cast<T>(1.25));
		output(ccm::fmod(x, y), static_cast<T>(0.5));
		output(ccm::remainder(x, y), static_cast<T>(0.5));
		output(ccm::remquo(x, y, &quotient), static_cast<T>(0.5));
		output(static_cast<T>(quotient), T{0});
		output(static_cast<T>(ccm::fpclassify(x)), static_cast<T>(ccm::fpclassify(T{1})));
		output(static_cast<T>(ccm::isfinite(x)), static_cast<T>(1));
		output(static_cast<T>(ccm::isinf(x)), static_cast<T>(0));
		output(static_cast<T>(ccm::isnan(x)), static_cast<T>(0));
		output(static_cast<T>(ccm::isnormal(x)), static_cast<T>(1));
		output(static_cast<T>(ccm::signbit(x)), static_cast<T>(0));
		output(static_cast<T>(ccm::isgreater(x, y)), static_cast<T>(0));
		output(static_cast<T>(ccm::isgreaterequal(x, y)), static_cast<T>(0));
		output(static_cast<T>(ccm::isless(x, y)), static_cast<T>(1));
		output(static_cast<T>(ccm::islessequal(x, y)), static_cast<T>(1));
		output(static_cast<T>(ccm::islessgreater(x, y)), static_cast<T>(1));
		output(static_cast<T>(ccm::isunordered(x, y)), static_cast<T>(0));
		output(ccm::exp(x), static_cast<T>(1.6487212707001281468486507878141635717L), 4);
		output(ccm::exp2(x), static_cast<T>(1.4142135623730950488016887242096980786L), 1);
		output(ccm::expm1(x), static_cast<T>(0.64872127070012814684865078781416357165L), 4);
		output(ccm::log(x), static_cast<T>(-0.69314718055994530941723212145817656808L), 4);
		output(ccm::log2(x), static_cast<T>(-1));
		output(ccm::log10(x), static_cast<T>(-0.30102999566398119521373889472449302677L), 4);
		output(ccm::log1p(x), static_cast<T>(0.40546510810816438197801311546434913657L), 4);
		output(ccm::logaddexp(x, y), static_cast<T>(2.20141327798275240949948280905709110525L), 4);
		output(ccm::copysign(x, y), static_cast<T>(0.5));
		output(ccm::frexp(x, &exponent), static_cast<T>(0.5));
		output(static_cast<T>(exponent), T{0});
		output(static_cast<T>(ccm::ilogb(x)), static_cast<T>(-1));
		output(ccm::ldexp(x, exponent), static_cast<T>(0.5));
		output(ccm::logb(x), static_cast<T>(-1));
		output(ccm::modf(x, &whole), static_cast<T>(0.5));
		output(whole, 0);
		output(ccm::nextafter(x, y), static_cast<T>(0.5 + eps / 2));
		output(ccm::nexttoward(x, static_cast<long double>(y)), static_cast<T>(0.5 + eps / 2));
		output(ccm::nextup(x), static_cast<T>(0.5 + eps / 2));
		output(ccm::nextdown(x), static_cast<T>(0.5 - eps / 4));
		output(ccm::scalbn(x, exponent), static_cast<T>(0.5));
		output(ccm::scalbln(x, exponent), static_cast<T>(0.5));
		output(ccm::acosh(y), static_cast<T>(1.316957896924816708625046347307968444L), 4);
		output(ccm::asinh(x), static_cast<T>(0.48121182505960344749775891342436842314L), 4);
		output(ccm::atanh(x), static_cast<T>(0.54930614433405484569762261846126285232L), 4);
		output(ccm::cosh(x), static_cast<T>(1.1276259652063807852262251614026720125L), 4);
		output(ccm::sinh(x), static_cast<T>(0.52109530549374736162242562641149155911L), 4);
		output(ccm::tanh(x), static_cast<T>(0.46211715726000975850231848364367254873L), 4);
		output(ccm::erf(x), static_cast<T>(0.52049987781304653768274665389196452874L), 2);
		output(ccm::erfc(x), static_cast<T>(0.47950012218695346231725334610803547126L), 2);
		output(ccm::gamma(x), static_cast<T>(1.7724538509055160272981674833411451828L), 4);
		output(ccm::tgamma(x), static_cast<T>(1.7724538509055160272981674833411451828L), 4);
		output(ccm::lgamma(x), static_cast<T>(0.57236494292470008707171367567652935582L), 4);
		output(ccm::lerp(x, y, z), static_cast<T>(0.875));
		output(ccm::ceil(x), static_cast<T>(1));
		output(ccm::floor(x), static_cast<T>(0));
		output(ccm::nearbyint(x), static_cast<T>(0));
		output(ccm::rint(x), static_cast<T>(0));
		output(ccm::round(x), static_cast<T>(1));
		output(ccm::trunc(x), static_cast<T>(0));
		output(ccm::cbrt(x), static_cast<T>(0.7937005259840997373758528196361541302L), 4);
		output(ccm::hypot(x, y), static_cast<T>(2.0615528128088302749107049279870385126L), 4);
		output(ccm::hypot(x, y, z), static_cast<T>(2.0766559657295187131460656862268730026L), 4);
		output(ccm::pow(x, y), static_cast<T>(0.25));
		output(ccm::sqrt(x), static_cast<T>(0.70710678118654752440084436210484903928L), 1);
		output(ccm::acos(x), static_cast<T>(1.0471975511965977461542144610931676281L), 4);
		output(ccm::asin(x), static_cast<T>(0.52359877559829887307710723054658381403L), 4);
		output(ccm::atan(x), static_cast<T>(0.46364760900080611621425623146121440203L), 4);
		output(ccm::atan2(x, y), static_cast<T>(0.24497866312686415417208248121127581091L), 4);
		output(ccm::cos(x), static_cast<T>(0.87758256189037271611628158260382965199L), 1);
		output(ccm::sin(x), static_cast<T>(0.47942553860420300027328793521557138808L), 1);
		output(ccm::tan(x), static_cast<T>(0.5463024898437905132551794657802853833L), 1);
		output(static_cast<T>(ccm::ext::approximately(x, y, z)), static_cast<T>(0));
		output(ccm::ext::clamp(x), static_cast<T>(0.5));
		output(ccm::ext::cubic(x, y, z, x, z), static_cast<T>(1.76171875));
		output(ccm::ext::degrees(x), static_cast<T>(28.647889756541160438399077407052585166L), 4);
		output(ccm::ext::delta_angle(x, y), static_cast<T>(1.5));
		output(ccm::ext::fract(x), static_cast<T>(0.5));
		output(ccm::ext::inverse_lerp(x, y, z), static_cast<T>(-0.16666666666666666666666666666666666667L), 4);
		output(ccm::ext::lerp_angle(x, y, z), static_cast<T>(0.875));
		output(ccm::ext::lerp_smooth(x, y, z, x), static_cast<T>(0.93933982822017871339873345684272644107L), 4);
		output(ccm::ext::move_towards(x, y, z), static_cast<T>(0.75));
		output(ccm::ext::move_towards_angle(x, y, z), static_cast<T>(0.75));
		output(ccm::ext::normalize(x), static_cast<T>(0.5));
		output(ccm::ext::ping_pong(x, y), static_cast<T>(0.5));
		output(ccm::ext::radians(x), static_cast<T>(0.0087266462599716478846184538424430635672L), 4);
		output(ccm::ext::rcp(x), static_cast<T>(2));
		output(ccm::ext::remap(x, y, z, x, z), static_cast<T>(0.20833333333333333333333333333333333333L), 4);
		output(ccm::ext::repeat(x, y), static_cast<T>(0.5));
		output(ccm::ext::saturate(x), static_cast<T>(0.5));
		output(ccm::ext::sign(x), static_cast<T>(1));
		output(ccm::ext::smoothstep(x, y, z), static_cast<T>(0));
		output(ccm::ext::step(y, x), static_cast<T>(0));
		output(ccm::ext::unlerp(x, y, z), static_cast<T>(-0.16666666666666666666666666666666666667L), 4);
		output(ccm::ext::unsafe::normalize(x), static_cast<T>(0.5));
		output(ccm::ext::unsafe::remap(x, y, z, x, z), static_cast<T>(0.20833333333333333333333333333333333333L), 4);
		output(ccm::ext::unsafe::repeat(x, y), static_cast<T>(0.5));
		output(ccm::ext::unsafe::unlerp(x, y, z), static_cast<T>(-0.16666666666666666666666666666666666667L), 4);
		return array_sqrt(x * T(18)) && array_reduction(x * T(14), y) && passed;
	}
#if !defined(CCM_CONFIG_FREESTANDING)
	template <typename T>
	bool reporting()
	{
	#if defined(CCM_CONFIG_DISABLE_ERRNO) || defined(__NO_MATH_ERRNO__) || defined(CCM_MATH_HAS_NO_ERRNO)
		constexpr bool writes_errno = false;
	#else
		constexpr bool writes_errno = true;
	#endif
	#if defined(CCM_CONFIG_DISABLE_FENV) || !defined(CCM_CONFIG_HAS_FENV) || defined(CCM_MATH_HAS_NO_EXCEPT)
		constexpr bool raises = false;
	#else
		constexpr bool raises = true;
	#endif
		const int saved_errno = errno;
		std::fenv_t env{};
		if (std::fegetenv(&env) != 0)
		{
			return false;
		}

		using Limits	 = std::numeric_limits<T>;
		constexpr T inf	 = Limits::infinity();
		constexpr T nan	 = Limits::quiet_NaN();
		constexpr T high = Limits::max();
		constexpr T low	 = Limits::denorm_min();
		using Operation	 = T (*)(T);

		struct Probe
		{
			const char * name;
			Operation operation;
			T input;
			T expected;
			int error;
			int flags;
		};

		const Probe probes[]{{"fmod",
							  [](T x)
							  {
								  return ccm::fmod(T(1), x);
							  },
							  0,
							  nan,
							  EDOM,
							  FE_INVALID},
							 {"remainder",
							  [](T x)
							  {
								  return ccm::remainder(x, T(1));
							  },
							  inf,
							  nan,
							  EDOM,
							  FE_INVALID},
							 {"remquo",
							  [](T x)
							  {
								  int q = 0;
								  return ccm::remquo(T(1), x, &q);
							  },
							  0,
							  nan,
							  EDOM,
							  FE_INVALID},
							 {"sqrt", ccm::sqrt<T>, -1, nan, EDOM, FE_INVALID},
							 {"logb", ccm::logb<T>, -T(0), -inf, ERANGE, FE_DIVBYZERO},
							 {"log", ccm::log<T>, -1, nan, EDOM, FE_INVALID},
							 {"log", ccm::log<T>, -T(0), -inf, ERANGE, FE_DIVBYZERO},
							 {"log2", ccm::log2<T>, -1, nan, EDOM, FE_INVALID},
							 {"log2", ccm::log2<T>, 0, -inf, ERANGE, FE_DIVBYZERO},
							 {"log10", ccm::log10<T>, -1, nan, EDOM, FE_INVALID},
							 {"log10", ccm::log10<T>, 0, -inf, ERANGE, FE_DIVBYZERO},
							 {"log1p", ccm::log1p<T>, -2, nan, EDOM, FE_INVALID},
							 {"log1p", ccm::log1p<T>, -1, -inf, ERANGE, FE_DIVBYZERO},
							 {"sin", ccm::sin<T>, inf, nan, EDOM, FE_INVALID},
							 {"cos", ccm::cos<T>, -inf, nan, EDOM, FE_INVALID},
							 {"tan", ccm::tan<T>, inf, nan, EDOM, FE_INVALID},
							 {"asin", ccm::asin<T>, 2, nan, EDOM, FE_INVALID},
							 {"acos", ccm::acos<T>, -2, nan, EDOM, FE_INVALID},
							 {"acosh", ccm::acosh<T>, 0, nan, EDOM, FE_INVALID},
							 {"atanh", ccm::atanh<T>, 2, nan, EDOM, FE_INVALID},
							 {"atanh", ccm::atanh<T>, -1, -inf, ERANGE, FE_DIVBYZERO},
							 {"tgamma", ccm::tgamma<T>, -1, nan, EDOM, FE_INVALID},
							 {"tgamma", ccm::tgamma<T>, -T(0), -inf, ERANGE, FE_DIVBYZERO},
							 {"lgamma", ccm::lgamma<T>, -1, inf, ERANGE, FE_DIVBYZERO},
							 {"pow",
							  [](T x)
							  {
								  return ccm::pow(x, T(0.5));
							  },
							  -1,
							  nan,
							  EDOM,
							  FE_INVALID},
							 {"pow",
							  [](T x)
							  {
								  return ccm::pow(x, T(-1));
							  },
							  0,
							  inf,
							  ERANGE,
							  FE_DIVBYZERO},
							 {"hypot3 subnormal",
							  [](T x)
							  {
								  return ccm::hypot(x, x, x);
							  },
							  low,
							  T(2) * low,
							  ERANGE,
							  FE_UNDERFLOW | FE_INEXACT},
							 {"hypot3 mixed",
							  [](T x)
							  {
								  return ccm::hypot(x, x, T(1));
							  },
							  low,
							  T(1),
							  EILSEQ,
							  FE_INEXACT},
							 {"hypot3 overflow",
							  [](T x)
							  {
								  return ccm::hypot(x, x, x);
							  },
							  high,
							  inf,
							  ERANGE,
							  FE_OVERFLOW | FE_INEXACT},
							 {"erf tiny", ccm::erf<T>, low, low, ERANGE, FE_UNDERFLOW | FE_INEXACT},
							 {"erfc large", ccm::erfc<T>, high, 0, ERANGE, FE_UNDERFLOW | FE_INEXACT},
							 {"tgamma small", ccm::tgamma<T>, low, inf, ERANGE, FE_OVERFLOW | FE_INEXACT},
							 {"tgamma large", ccm::tgamma<T>, high, inf, ERANGE, FE_OVERFLOW | FE_INEXACT},
							 {"lgamma", ccm::lgamma<T>, high, inf, ERANGE, FE_OVERFLOW | FE_INEXACT},
							 {"exp", ccm::exp<T>, high, inf, ERANGE, FE_OVERFLOW | FE_INEXACT},
							 {"exp2", ccm::exp2<T>, high, inf, ERANGE, FE_OVERFLOW | FE_INEXACT},
							 {"expm1", ccm::expm1<T>, high, inf, ERANGE, FE_OVERFLOW | FE_INEXACT},
							 {"sinh", ccm::sinh<T>, -high, -inf, ERANGE, FE_OVERFLOW | FE_INEXACT},
							 {"cosh", ccm::cosh<T>, high, inf, ERANGE, FE_OVERFLOW | FE_INEXACT},
							 {"exp", ccm::exp<T>, -high, 0, ERANGE, FE_UNDERFLOW | FE_INEXACT},
							 {"exp2", ccm::exp2<T>, -high, 0, ERANGE, FE_UNDERFLOW | FE_INEXACT},
							 {"ldexp",
							  [](T x)
							  {
								  return ccm::ldexp(x, 1);
							  },
							  high,
							  inf,
							  ERANGE,
							  FE_OVERFLOW | FE_INEXACT},
							 {"scalbln",
							  [](T x)
							  {
								  return ccm::scalbln(x, -2L);
							  },
							  low,
							  0,
							  ERANGE,
							  FE_UNDERFLOW | FE_INEXACT}};
		bool passed = true;

		for (const auto & test : probes)
		{
			const int sticky = (test.flags & FE_INEXACT) ? FE_DIVBYZERO : FE_INEXACT;
			if (std::feclearexcept(FE_ALL_EXCEPT) || std::feraiseexcept(sticky))
			{
				passed = false;
				break;
			}

			volatile T arg	   = test.input;
			errno			   = EILSEQ;
			volatile T result  = test.operation(arg);
			const int observed = errno;
			const int flags	   = std::fetestexcept(FE_ALL_EXCEPT);
			const bool valid = ccm::isnan(test.expected) ? ccm::isnan(result) : result == test.expected && ccm::signbit(result) == ccm::signbit(test.expected);
			const int expected_errno = writes_errno ? test.error : EILSEQ;
			const int expected_flags = sticky | (raises ? test.flags : 0);
			if (!valid || observed != expected_errno || flags != expected_flags)
			{
				std::fprintf(stderr,
							 "%s p=%d valid=%d errno=%d expected=%d flags=%d expected=%d\n",
							 test.name,
							 Limits::digits,
							 static_cast<int>(valid),
							 observed,
							 expected_errno,
							 flags,
							 expected_flags);
				passed = false;
			}
		}

		using Bits = ccm::_internal::support::fp::FPBits<T>;
		using Sign = ccm::_internal::types::Sign;

		struct NanProbe
		{
			const char * name;
			Operation apply;
		};

		const NanProbe propagation[]{{"fmax-both",
									  [](T v)
									  {
										  return ccm::fmax(v, v);
									  }},
									 {"fmin-both",
									  [](T v)
									  {
										  return ccm::fmin(v, v);
									  }},
									 {"fma-x",
									  [](T v)
									  {
										  return ccm::fma(v, T(1), T(1));
									  }},
									 {"fma-y",
									  [](T v)
									  {
										  return ccm::fma(T(1), v, T(1));
									  }},
									 {"fma-z",
									  [](T v)
									  {
										  return ccm::fma(T(1), T(1), v);
									  }},
									 {"pow-x",
									  [](T v)
									  {
										  return ccm::pow(v, T(3));
									  }},
									 {"pow-y",
									  [](T v)
									  {
										  return ccm::pow(T(3), v);
									  }},
									 {"fdim-x",
									  [](T v)
									  {
										  return ccm::fdim(v, T(1));
									  }},
									 {"fdim-y",
									  [](T v)
									  {
										  return ccm::fdim(T(1), v);
									  }},
									 {"logb", ccm::logb<T>},
									 {"frexp",
									  [](T v)
									  {
										  int k{};
										  return ccm::frexp(v, &k);
									  }},
									 {"modf",
									  [](T v)
									  {
										  T k{};
										  return ccm::modf(v, &k);
									  }},
									 {"modf-int",
									  [](T v)
									  {
										  T k{};
										  ccm::modf(v, &k); // NOLINT(bugprone-unused-return-value)
										  return k;
									  }},
									 {"ldexp",
									  [](T v)
									  {
										  return ccm::ldexp(v, 1);
									  }},
									 {"scalbn",
									  [](T v)
									  {
										  return ccm::scalbn(v, 1);
									  }},
									 {"scalbln",
									  [](T v)
									  {
										  return ccm::scalbln(v, 1L);
									  }},
									 {"nextafter-x",
									  [](T v)
									  {
										  return ccm::nextafter(v, T(1));
									  }},
									 {"nextafter-y",
									  [](T v)
									  {
										  return ccm::nextafter(T(1), v);
									  }},
									 {"nexttoward-x",
									  [](T v)
									  {
										  return ccm::nexttoward(v, 1.L);
									  }},
									 {"ceil", ccm::ceil<T>},
									 {"floor", ccm::floor<T>},
									 {"round", ccm::round<T>},
									 {"trunc", ccm::trunc<T>},
									 {"nearbyint", ccm::nearbyint<T>},
									 {"rint", ccm::rint<T>},
									 {"sin", ccm::sin<T>},
									 {"cos", ccm::cos<T>},
									 {"tan", ccm::tan<T>},
									 {"exp", ccm::exp<T>},
									 {"exp2", ccm::exp2<T>},
									 {"expm1", ccm::expm1<T>},
									 {"log", ccm::log<T>},
									 {"log2", ccm::log2<T>},
									 {"log10", ccm::log10<T>},
									 {"log1p", ccm::log1p<T>},
									 {"asin", ccm::asin<T>},
									 {"acos", ccm::acos<T>},
									 {"atan", ccm::atan<T>},
									 {"atan2-y",
									  [](T v)
									  {
										  return ccm::atan2(v, T(1));
									  }},
									 {"atan2-x",
									  [](T v)
									  {
										  return ccm::atan2(T(1), v);
									  }},
									 {"sinh", ccm::sinh<T>},
									 {"cosh", ccm::cosh<T>},
									 {"tanh", ccm::tanh<T>},
									 {"asinh", ccm::asinh<T>},
									 {"acosh", ccm::acosh<T>},
									 {"atanh", ccm::atanh<T>},
									 {"erf", ccm::erf<T>},
									 {"erfc", ccm::erfc<T>},
									 {"tgamma", ccm::tgamma<T>},
									 {"lgamma", ccm::lgamma<T>},
									 {"sqrt", ccm::sqrt<T>},
									 {"cbrt", ccm::cbrt<T>},
									 {"hypot3",
									  [](T v)
									  {
										  return ccm::hypot(T(2), T(1), v);
									  }},
									 {"hypot",
									  [](T v)
									  {
										  return ccm::hypot(v, T(1));
									  }},
									 {"fmod-x",
									  [](T v)
									  {
										  return ccm::fmod(v, T(1));
									  }},
									 {"fmod-y",
									  [](T v)
									  {
										  return ccm::fmod(T(1), v);
									  }},
									 {"remainder-x",
									  [](T v)
									  {
										  return ccm::remainder(v, T(1));
									  }},
									 {"remainder-y",
									  [](T v)
									  {
										  return ccm::remainder(T(1), v);
									  }},
									 {"remquo-x",
									  [](T v)
									  {
										  int q{};
										  return ccm::remquo(v, T(1), &q);
									  }},
									 {"remquo-y",
									  [](T v)
									  {
										  int q{};
										  return ccm::remquo(T(1), v, &q);
									  }}};
		const auto quiet = Bits::quiet_nan(Sign::NEG, 0x123);

		for (int signaling = 0; signaling < 2; ++signaling)
		{
			const auto input = signaling ? Bits::signaling_nan(Sign::NEG, 0x123) : quiet;

			for (const auto & test : propagation)
			{
				// Loading a signaling NaN into an x87 register can quiet it before we call the function.
				const auto source			= input.uintval();
				const volatile auto * bytes = reinterpret_cast<const volatile unsigned char *>(&source);
				T object{};
				static_assert(sizeof(source) == sizeof(object));
				auto * storage = reinterpret_cast<unsigned char *>(&object);

				for (std::size_t j = 0; j < sizeof(object); ++j)
				{
					storage[j] = bytes[j];
				}

				if (std::feclearexcept(FE_ALL_EXCEPT))
				{
					passed = false;
					break;
				}

				errno			   = EILSEQ;
				volatile T answer  = test.apply(object);
				const int observed = errno;
				const int flags	   = std::fetestexcept(FE_ALL_EXCEPT);
				const Bits result(answer);
				const bool payload = !ccm::_internal::support::fp::deterministic_math || result.uintval() == quiet.uintval();
				if (!result.is_quiet_nan() || !payload || observed != EILSEQ || flags != (raises && signaling ? FE_INVALID : 0))
				{
					std::fprintf(stderr,
								 "%s p=%d snan=%d quiet=%d payload=%d errno=%d flags=%d\n",
								 test.name,
								 Limits::digits,
								 signaling,
								 static_cast<int>(result.is_quiet_nan()),
								 static_cast<int>(payload),
								 observed,
								 flags);
					passed = false;
				}
			}
		}

		const int modes[]{FE_TONEAREST, FE_DOWNWARD, FE_UPWARD, FE_TOWARDZERO};

		for (int mode : modes)
		{
			if (std::fesetround(mode) != 0)
			{
				passed = false;
				continue;
			}

			volatile T divisor = T(1.5);

			// Set the sign explicitly as repeated addition can give us -0 when rounding down.
			for (int j = 0; j < 20; ++j)
			{
				const int n		  = j < 10 ? j : 10 - j;
				const T magnitude = j % 10 == 0 ? T(0) : T(j % 10) * divisor;
				const T x		  = j < 10 ? magnitude : -magnitude;
				const T y		  = divisor;
				int q			  = 0;
				const T results[]{ccm::fmod(x, y), ccm::remainder(x, y), ccm::remquo(x, y, &q)};

				for (T result : results)
				{
					if (result != T(0) || ccm::signbit(result) != (j >= 10) || q % 8 != n % 8)
					{
						std::fprintf(stderr, "remainder p=%d mode=%d multiple=%d quotient=%d\n", Limits::digits, mode, n, q);
						passed = false;
						break;
					}
				}
			}
		}

		const int restored = std::fesetenv(&env);
		errno			   = saved_errno;
		return passed && restored == 0;
	}
#endif
} // namespace

#if defined(__STDC_HOSTED__) && !__STDC_HOSTED__
// The freestanding language mode gives an ordinary C++ function a mangled name.
extern "C"
#endif
	int main()
{
#if !defined(CCM_CONFIG_FREESTANDING)
	const bool single = reporting<float>();
	const bool dbl	  = reporting<double>();
	const bool wide	  = reporting<long double>();
	if (!single || !dbl || !wide)
	{
		return 2;
	}
#endif
	volatile int n	= 3;
	const int value = n;
	const char payload[]{static_cast<char>('0' + value), '\0'};
	const bool nans			   = ccm::isnan(ccm::nan(payload)) && ccm::isnan(ccm::nanf(payload)) && ccm::isnan(ccm::nanl(payload));
	volatile float zero32	   = 0.0F;
	volatile long double zeroL = 0.0L;
	return integer_functions(value) && aliases(zero32, zero32 + 1.0F, zero32 + 2.0F) && aliases(zeroL, zeroL + 1.0L, zeroL + 2.0L) && nans &&
				   exercise<float>() && exercise<double>() && exercise<long double>()
			   ? 0
			   : 1;
}

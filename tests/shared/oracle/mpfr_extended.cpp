#include "oracle/mpfr_scalar.hpp"

#include <ccmath/__internal/config/type_support.hpp>
#include <ccmath/ccmath.hpp>
#include <ccmath/math/power/__hypot/kernel.hpp>

#include <cmath>
#include <cstddef>
#include <iomanip>
#include <iostream>
#include <limits>
#include <random>

#if defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT80) || defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT128)
namespace
{
	using Limits	 = std::numeric_limits<long double>;
	namespace gen	 = ccm::_internal::gen;
	namespace impl	 = ccm::_internal::impl;
	namespace oracle = ccm::test::oracle;

	struct ExtendedOracle
	{
		oracle::mpfr_scratch<2> scratch;
		std::size_t tested{};
		std::size_t adjacent{};
		std::size_t failed{};

		void check(const char * name, long double actual, int rounding, long double x, long double y = 0.0L)
		{
			mpfr_subnormalize(scratch.out, rounding, MPFR_RNDN);
			const auto expected = oracle::mpfr_get_scalar<long double>(scratch.out, MPFR_RNDN);
			++tested;

			if ((actual == expected && std::signbit(actual) == std::signbit(expected)) || (std::isnan(actual) && std::isnan(expected)))
			{
				return;
			}

			if (std::isfinite(expected) && std::isfinite(actual) && std::signbit(actual) == std::signbit(expected) &&
				std::nextafter(expected, actual) == actual)
			{
				++adjacent;
				return;
			}

			if (failed++ < 16)
			{
				std::cout << std::hexfloat << name << " x=" << x << " y=" << y << " expected=" << expected << " actual=" << actual << '\n';
			}
		}

		template <typename Operation>
		void unary(const char * name, long double x, long double actual, Operation operation)
		{
			oracle::mpfr_set_scalar(scratch.in[0], x);
			check(name, actual, operation(scratch.out, scratch.in[0], MPFR_RNDN), x);
		}

		template <typename Operation>
		void binary(const char * name, long double x, long double y, long double actual, Operation operation)
		{
			oracle::mpfr_set_scalar(scratch.in[0], x);
			oracle::mpfr_set_scalar(scratch.in[1], y);
			check(name, actual, operation(scratch.out, scratch.in[0], scratch.in[1], MPFR_RNDN), x, y);
		}

		void trigonometric(long double x)
		{
			unary("sin", x, gen::sin_gen(x), mpfr_sin);
			unary("cos", x, gen::cos_gen(x), mpfr_cos);
			unary("tan", x, gen::tan_gen(x), mpfr_tan);
			unary("atan", x, impl::atan_impl(x), mpfr_atan);
		}

		void exponential(long double x)
		{
			unary("exp", x, gen::exp_gen(x), mpfr_exp);
			unary("expm1", x, gen::expm1_gen(x), mpfr_expm1);
			unary("exp2", x, gen::exp2_gen(x), mpfr_exp2);
		}

		void logarithmic(long double x)
		{
			unary("log", x, gen::log_gen(x), mpfr_log);
			unary("log2", x, gen::log2_gen(x), mpfr_log2);
			unary("log10", x, gen::log10_gen(x), mpfr_log10);
			unary("log1p", x, gen::log1p_gen(x), mpfr_log1p);
		}

		void gamma(long double x)
		{
			unary("tgamma", x, ccm::tgammal(x), mpfr_gamma);
			oracle::mpfr_set_scalar(scratch.in[0], x);
			int sign{};
			check("lgamma", ccm::lgammal(x), mpfr_lgamma(scratch.out, &sign, scratch.in[0], MPFR_RNDN), x);
		}
	};
} // namespace

int main()
{
	constexpr int bottom = Limits::min_exponent - Limits::digits;
	if (mpfr_set_emin(bottom + 1) != 0 || mpfr_set_emax(Limits::max_exponent) != 0)
	{
		return 1;
	}

	ExtendedOracle campaign;
	campaign.scratch.ensure(Limits::digits);
	std::mt19937_64 random{0xccee12U};

	for (int exponent = bottom; exponent < Limits::max_exponent; ++exponent)
	{
		const long double fraction = std::ldexp(static_cast<long double>(random() >> 1), -63) + std::ldexp(static_cast<long double>(random()), -127);
		const long double x		   = std::ldexp(1.0L + fraction, exponent);
		const long double y		   = std::ldexp(1.0L + fraction, -exponent / 2);
		campaign.trigonometric(exponent % 2 == 0 ? x : -x);
		campaign.logarithmic(x);
		campaign.exponential((fraction - 0.5L) * 24000.0L);
		campaign.unary("cbrt", -x, gen::cbrt_gen(-x), mpfr_cbrt);
		campaign.unary("acos", fraction, impl::acos_impl(fraction), mpfr_acos);
		campaign.unary("asin", -fraction, impl::asin_impl(-fraction), mpfr_asin);
		campaign.binary("atan2", x, -y, impl::atan2_impl(x, -y), mpfr_atan2);
		campaign.binary("hypot", x, y, gen::hypot_gen(x, y), mpfr_hypot);
		campaign.binary("pow", x, fraction, gen::pow_gen(x, fraction), mpfr_pow);
		campaign.gamma(3580.0L * (fraction - 0.5L));
	}

	constexpr long double infinity = Limits::infinity();
	const auto tiny_power		   = [&](long double base, long double power)
	{
		for (long double x : {std::nextafter(base, -infinity), base, std::nextafter(base, infinity)})
		{
			campaign.binary("pow", x, power, gen::pow_gen(x, power), mpfr_pow);
		}
	};

	tiny_power(0x3p-8200L, 2.0L);		   // Center gives 9 * 2^-16400.
	tiny_power(-0x3p-5464L, 3.0L);		   // Center gives -27 * 2^-16392.
	tiny_power(0x9p-10928L, 1.5L);		   // Center gives 27 * 2^-16392.
	tiny_power(0x1p-16384L, 0x1.fff8p-1L); // Center gives 2^-16383.

	for (long double edge : {0.0L, -0.0L, Limits::denorm_min(), Limits::min(), 1.0L, ccm::numbers::pi_v<long double> / 2, 0x1p1024L, 0x1p16000L, Limits::max()})
	{
		for (long double x : {std::nextafter(edge, -infinity), edge, std::nextafter(edge, infinity)})
		{
			campaign.trigonometric(x);
			campaign.logarithmic(x);
			campaign.binary("hypot", x, x, gen::hypot_gen(x, x), mpfr_hypot);
			campaign.binary("atan2", -x, Limits::max(), impl::atan2_impl(-x, Limits::max()), mpfr_atan2);
			campaign.unary("log1p", -x, gen::log1p_gen(-x), mpfr_log1p);
		}
	}

	for (long double edge : {static_cast<long double>(bottom - 1),
							 static_cast<long double>(bottom),
							 std::log(Limits::denorm_min()) - ccm::numbers::ln2_v<long double>,
							 std::log(Limits::min()),
							 std::log(Limits::max()),
							 static_cast<long double>(Limits::max_exponent)})
	{
		for (long double x : {std::nextafter(edge, -infinity), edge, std::nextafter(edge, infinity)})
		{
			campaign.exponential(x);
			campaign.binary("pow", 2.0L, x, gen::pow_gen(2.0L, x), mpfr_pow);
		}
	}

	for (long double center : {-1800.0L, -176.0L, -32.0L, -3.0L, -2.0L, -1.0L, 0.0L, 1.0L, 2.0L, 32.0L, 0x6.db8c603359a971081bc4a2e9dfdp+8L})
	{
		campaign.gamma(std::nextafter(center, -infinity));
		campaign.gamma(center);
		campaign.gamma(std::nextafter(center, infinity));
	}

	std::cout << "generic long double digits=" << Limits::digits << " nearest tested=" << campaign.tested << " adjacent=" << campaign.adjacent
			  << " failures=" << campaign.failed << '\n';
	return campaign.failed == 0 ? 0 : 1;
}
#else
int main()
{
	return 77;
}
#endif

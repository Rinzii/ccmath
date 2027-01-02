#include "ccmath/math/expo/logaddexp.hpp"
#include "mpfr_scalar.hpp"
#include "utils/fenv_fixture.hpp"
#include "utils/fp_matcher.hpp"
#include "utils/test_runtime.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cfenv>
#include <cmath>
#include <iomanip>
#include <limits>
#include <random>

namespace
{
	using namespace ccm::test::oracle;

	template <typename T>
	void check_logaddexp(T x, T y)
	{
		const T hi	  = (std::max)(x, y);
		const T lo	  = (std::min)(x, y);
		auto & bounds = thread_scratch<3>();
		bounds.ensure(384);
		mpfr_set_scalar(bounds.in[0], hi == 0 ? T{0} : hi);
		mpfr_set_scalar(bounds.in[1], lo);
		const auto evaluate = [&](mpfr_ptr endpoint, mpfr_rnd_t direction)
		{
			mpfr_sub(endpoint, bounds.in[1], bounds.in[0], direction);
			mpfr_exp(endpoint, endpoint, direction);
			mpfr_log1p(endpoint, endpoint, direction);
			mpfr_add(endpoint, bounds.in[0], endpoint, direction);
		};

		evaluate(bounds.in[2], MPFR_RNDD);
		evaluate(bounds.out, MPFR_RNDU);

		for (const int mode : ccm::test::kCcmathRoundingModes)
		{
			SCOPED_TRACE(::testing::Message() << std::hexfloat << x << ", " << y << ", " << ccm::test::RoundingModeName(mode));
			const auto direction = fe_to_mpfr_rounding(mode);
			T lower				 = mpfr_get_scalar<T>(bounds.in[2], direction);
			const T upper		 = mpfr_get_scalar<T>(bounds.out, direction);
			if (lower == hi && (mode == FE_UPWARD || (mode == FE_TOWARDZERO && hi < 0)))
			{
				lower = std::nextafter(hi, std::numeric_limits<T>::infinity());
			}

			ASSERT_EQ(lower, upper);
			ASSERT_EQ(std::signbit(lower), std::signbit(upper));

			const ccm::test::ScopedRoundingMode rounding(mode);
			ASSERT_TRUE(rounding.active());
			ASSERT_TRUE(ccm::test::ClearFenvExceptions());
			const T rounded = ccm::logaddexp(ccm::test::runtime_value(x), ccm::test::runtime_value(y));
			const int flags = std::fetestexcept(FE_INVALID | FE_DIVBYZERO | FE_OVERFLOW | FE_UNDERFLOW);
			ccm::test::ExpectFpEq(rounded, upper);
			ccm::test::ExpectFpEq(ccm::_internal::gen::logaddexp_gen(y, x), upper);
			EXPECT_GE(rounded, hi);
			if (std::isnormal(upper) && std::abs(upper) > std::numeric_limits<T>::min())
			{
				EXPECT_EQ(flags, 0);
			}
		}
	}

	template <typename T>
	void check_logaddexp_midpoints()
	{
		auto & scratch = thread_scratch<4>();
		scratch.ensure(384);
		auto & gap		= scratch.in[0];
		auto & midpoint = scratch.in[1];
		auto & weight	= scratch.in[2];
		auto & partner	= scratch.out;

		constexpr int precision = std::numeric_limits<T>::digits;
		constexpr int exponent	= 11 - precision;

		for (unsigned half_steps = 1; half_steps < 128; half_steps += 2)
		{
			mpfr_set_ui_2exp(gap, half_steps, exponent - precision, MPFR_RNDN);
			mpfr_expm1(gap, gap, MPFR_RNDN);
			mpfr_log(gap, gap, MPFR_RNDN);

			for (const double anchor : {-1.5, 1.5})
			{
				mpfr_add_d(partner, gap, std::ldexp(anchor, exponent), MPFR_RNDN);
				const T lo = mpfr_get_scalar<T>(partner, MPFR_RNDN);
				mpfr_set_scalar(partner, lo);
				mpfr_sub(partner, partner, gap, MPFR_RNDN);
				check_logaddexp(mpfr_get_scalar<T>(partner, MPFR_RNDD), lo);
				check_logaddexp(mpfr_get_scalar<T>(partner, MPFR_RNDU), lo);
			}

			mpfr_set_scalar(midpoint, std::log(T{2}));
			mpfr_set_ui_2exp(weight, half_steps, -precision - 1, MPFR_RNDN);
			mpfr_add(midpoint, midpoint, weight, MPFR_RNDN);
			mpfr_expm1(weight, midpoint, MPFR_RNDN);
			mpfr_log(weight, weight, MPFR_RNDN);
			const T x = mpfr_get_scalar<T>(weight, MPFR_RNDN);
			mpfr_set_scalar(weight, x);
			mpfr_exp(weight, weight, MPFR_RNDN);
			mpfr_exp(partner, midpoint, MPFR_RNDN);
			mpfr_sub(partner, partner, weight, MPFR_RNDN);
			mpfr_log(partner, partner, MPFR_RNDN);
			check_logaddexp(x, mpfr_get_scalar<T>(partner, MPFR_RNDD));
			check_logaddexp(x, mpfr_get_scalar<T>(partner, MPFR_RNDU));
		}
	}

	template <typename T>
	void logaddexp_samples()
	{
		const ccm::test::ScopedFenvEnvironment environment;
		ASSERT_TRUE(environment.active());
		check_logaddexp_midpoints<T>();
		constexpr T maximum = std::numeric_limits<T>::max();
		constexpr T normal	= std::numeric_limits<T>::min();
		constexpr T tiny	= std::numeric_limits<T>::denorm_min();
		const T binade		= std::ldexp(T{1}, std::numeric_limits<T>::digits);

		for (const T hi : {maximum, -maximum, binade, -binade, T{1}, T{-1}, normal, -normal, tiny, -tiny, T{0}})
		{
			check_logaddexp(hi, hi);
			check_logaddexp(hi, -maximum);
			check_logaddexp(hi, std::log(normal));
			check_logaddexp(hi, std::log(tiny));
		}

		const T minus_ln2  = -std::log(T{2});
		const T spacing	   = std::nextafter(minus_ln2, T{0}) - minus_ln2;
		constexpr T cutoff = static_cast<T>(std::numeric_limits<T>::digits + 3 - std::numeric_limits<T>::min_exponent) * T{0x1.64p-1};

		for (const T boundary : {-cutoff, T{-512}, T{64} * minus_ln2, minus_ln2, T{-0x1p-64}})
		{
			check_logaddexp(T{0}, std::nextafter(boundary, -maximum));
			check_logaddexp(T{0}, boundary);
			check_logaddexp(T{0}, std::nextafter(boundary, T{0}));
		}

		for (int i = -16; i < 16; ++i)
		{
			for (int j = -16; j < 16; ++j)
			{
				check_logaddexp(minus_ln2 + (static_cast<T>(i) * spacing), minus_ln2 + (static_cast<T>(j) * spacing));
			}
		}

		std::mt19937_64 engine(20261221);
		std::uniform_real_distribution<T> central(-8, 8);
		std::uniform_real_distribution<T> tail(std::log(tiny) - 4, 0);

		for (int i = 0; i < 1024; ++i)
		{
			const T a = central(engine);
			const T b = central(engine);
			check_logaddexp(a, b);

			const T gap = tail(engine);
			check_logaddexp(T{0}, gap);
			const T weight = -std::exp(gap);
			check_logaddexp(weight, gap);

			const T leading = -std::exp((-std::abs(a) * T{4}) - T{1});
			const T partner = std::log(-std::expm1(leading));
			check_logaddexp(leading, partner);
			check_logaddexp(leading, std::nextafter(partner, T{0}));
		}
	}
} // namespace

TEST(LogaddexpMpfr, Float)
{
	logaddexp_samples<float>();
}

TEST(LogaddexpMpfr, Double)
{
	logaddexp_samples<double>();
}

TEST(LogaddexpMpfr, LongDouble)
{
	logaddexp_samples<long double>();
}

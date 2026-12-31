// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "mpfr_scalar.hpp"
#include "x87_control.hpp"

#include <ccmath/math/power/sqrt.hpp>

#include <cerrno>
#include <cfenv>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <limits>
#include <random>

namespace
{
	using namespace ccm::test::oracle;
	using Limits = std::numeric_limits<long double>;
#if defined(CCM_CONFIG_DISABLE_ERRNO) || defined(__NO_MATH_ERRNO__) || defined(CCM_MATH_HAS_NO_ERRNO)
	constexpr bool writes_errno = false;
#else
	constexpr bool writes_errno = true;
#endif
#if defined(CCM_CONFIG_DISABLE_FENV) || !defined(CCM_CONFIG_HAS_FENV) || defined(CCM_MATH_HAS_NO_EXCEPT)
	constexpr bool reports = false;
#else
	constexpr bool reports = true;
#endif

	// Prevent the compiler from reusing a result across x87 precision changes.
#if defined(_MSC_VER)
	__declspec(noinline)
#elif defined(__GNUC__) || defined(__clang__)
	__attribute__((noinline))
#endif
	long double root(long double x)
	{
		return ccm::sqrt(x);
	}
} // namespace

int main()
{
	mpfr_scratch<1> ref;
	ref.ensure(Limits::digits);
	unsigned long long bad	 = 0;
	unsigned long long total = 0;
	const int initial		 = std::fegetround();

	for (int mode : {FE_TONEAREST, FE_DOWNWARD, FE_UPWARD, FE_TOWARDZERO})
	{
		if (std::fesetround(mode) != 0)
		{
			return 2;
		}

		const auto rnd = fe_to_mpfr_rounding(mode);
#ifdef CCM_TEST_X87
		const auto old = control_word();

		// Only change the x87 precision for the call to ccm::sqrt.
		const auto full = static_cast<unsigned short>(old | 0x300U);
		set_control(full);
		constexpr unsigned settings[] = {0x300U, 0x200U, 0U};
#else
		constexpr unsigned settings[] = {0U};
#endif
		for (unsigned precision : settings)
		{
			for (int i = 0; i < 4; ++i)
			{
				volatile long double input = i == 0 ? -1.L : i == 1 ? -Limits::infinity() : i == 2 ? Limits::quiet_NaN() : Limits::signaling_NaN();
				if (std::feclearexcept(FE_ALL_EXCEPT) || std::feraiseexcept(FE_DIVBYZERO))
				{
					return 2;
				}

				errno = ERANGE;
#ifdef CCM_TEST_X87
				const auto selected = static_cast<unsigned short>((full & ~0x300U) | precision);
				set_control(selected);
#endif

				const long double y = root(input);
				const int code		= errno;
				const int flags		= std::fetestexcept(FE_ALL_EXCEPT);
#ifdef CCM_TEST_X87
				const bool preserved = control_word() == selected;
				set_control(full);
#else
				const bool preserved = true;
#endif
				const int need = FE_DIVBYZERO | ((i != 2 && reports) ? FE_INVALID : 0);
				if (!std::isnan(y) || code != (writes_errno && i < 2 ? EDOM : ERANGE) || flags != need || !preserved)
				{
					if (++bad <= 12)
					{
						std::printf(
							"special=%d mode=%x pc=%x flags=%x expected=%x errno=%d preserved=%d\n", i, mode, precision, flags, need, code, int(preserved));
					}
				}
			}
		}

		const auto test = [&](long double x)
		{
			mpfr_set_ld(ref.in[0], x, MPFR_RNDN);
			const int inexact	= mpfr_sqrt(ref.out, ref.in[0], rnd);
			const auto expected = mpfr_get_scalar<long double>(ref.out, MPFR_RNDN);

			for (unsigned precision : settings)
			{
				volatile long double input = x;
				if (std::feclearexcept(FE_ALL_EXCEPT))
				{
					return false;
				}

				errno = 0;
#ifdef CCM_TEST_X87
				const auto selected = static_cast<unsigned short>((full & ~0x300U) | precision);
				set_control(selected);
#endif
				const long double y = root(input);
				const int code		= errno;
#ifdef CCM_TEST_X87
				const bool preserved = control_word() == selected;
				set_control(full);
#else
				const bool preserved = true;
#endif
				const int flags = std::fetestexcept(FE_ALL_EXCEPT);
				++total;
				if (y != expected || std::signbit(y) != std::signbit(expected) || code != 0 || !preserved ||
					(flags & (FE_INVALID | FE_DIVBYZERO | FE_OVERFLOW | FE_UNDERFLOW)) || (!inexact && (flags & FE_INEXACT)) ||
					(reports && inexact && !(flags & FE_INEXACT)))
				{
					if (++bad <= 12)
					{
						std::printf("x=%La mode=%x pc=%x got=%La expected=%La flags=%x errno=%d preserved=%d\n",
									x,
									mode,
									precision,
									y,
									expected,
									flags,
									code,
									int(preserved));
					}
				}
			}

			return true;
		};

		for (long double x : {0.0L, -0.0L, 1.0L, 2.0L, 4.0L, Limits::infinity(), Limits::max(), Limits::min(), Limits::denorm_min()})
		{
			if (!test(x))
			{
				return 2;
			}
		}

		// An exact square with a 25-bit root exposes spurious inexact at reduced precision.
		if (!test(0x1.000002000001p0L))
		{
			return 2;
		}

		std::mt19937_64 rng(0x53515254);

		for (int e = Limits::min_exponent - Limits::digits; e < Limits::max_exponent; ++e)
		{
			const auto power = std::ldexp(1.0L, e);
			const auto f	 = 1.0L + std::ldexp(static_cast<long double>(rng() >> 1), -63);
			if (!test(power) || !test(std::nextafter(power, 0.0L)) || !test(std::nextafter(power, Limits::max())) || !test(std::ldexp(f, e)))
			{
				return 2;
			}
		}
#ifdef CCM_TEST_X87
		set_control(old);
#endif
	}

	std::printf("sqrt p%d extended evaluations=%llu wrong=%llu\n", Limits::digits, total, bad);
	return std::fesetround(initial) != 0 || bad != 0;
}

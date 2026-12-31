// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "mpfr_scalar.hpp"

#include <ccmath/__internal/support/fp/range_result.hpp>

#include <cerrno>
#include <cfenv>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <limits>
#include <random>
#include <type_traits>

#if defined(__SSE2__) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2) || (defined(_M_X64) && !defined(_M_ARM64EC))
	#include <immintrin.h>
	#define CCM_TEST_CORRECTION_MXCSR
#endif

namespace
{
	using namespace ccm::test::oracle;
	using ccm::_internal::support::fp::round_with_small_correction;
	using ccm::_internal::types::Sign;
	namespace fenv = ccm::_internal::support::fenv;

	template <class T>
	bool run()
	{
		using L					  = std::numeric_limits<T>;
		constexpr bool exceptions = (fenv::ccm_math_err_handling() & fenv::get_mode(fenv::ccm_math_err_mode::eErrnoExcept)) != 0;
		constexpr bool errors	  = (fenv::ccm_math_err_handling() & fenv::get_mode(fenv::ccm_math_err_mode::eErrno)) != 0;
		mpfr_scratch<2> ref;
		ref.ensure(2 * L::digits + 8);
		std::uint64_t cases = 0, wrong = 0;

		for (int mode : {FE_TONEAREST, FE_DOWNWARD, FE_UPWARD, FE_TOWARDZERO})
		{
			if (std::fesetround(mode) != 0)
			{
				return false;
			}
#if !defined(CCM_CONFIG_HAS_FENV) || defined(CCM_MATH_HAS_ASSUME_ROUND_NEAREST_ONLY)
			// CCM_MATH_NO_EXCEPT alone still honors the host rounding mode.
			constexpr auto rnd = MPFR_RNDN;
#else
			const auto rnd = fe_to_mpfr_rounding(mode);
#endif
			const auto check = [&](T x, Sign direction, bool preset, auto evaluate)
			{
				mpfr_set_scalar(ref.in[0], x);
				mpfr_abs(ref.in[1], ref.in[0], MPFR_RNDN);
				mpfr_div_2ui(ref.in[1], ref.in[1], L::digits + 5, MPFR_RNDN);
				const int status = direction.is_neg() ? mpfr_sub(ref.out, ref.in[0], ref.in[1], MPFR_RNDN) : mpfr_add(ref.out, ref.in[0], ref.in[1], MPFR_RNDN);
				const T expected = x == 0 ? x : mpfr_get_scalar<T>(ref.out, rnd);
				const bool tiny	 = x != 0 && (std::abs(x) < L::min() || std::abs(expected) < L::min());
				const bool overflow	 = std::isinf(expected);
				const int want		 = exceptions ? ((x != 0 ? FE_INEXACT : 0) | (tiny ? FE_UNDERFLOW : 0) | (overflow ? FE_OVERFLOW : 0)) : 0;
				const int want_error = errors && (tiny || overflow) ? ERANGE : 0;
				std::feclearexcept(FE_ALL_EXCEPT);
				if (preset)
				{
					std::feraiseexcept(FE_DIVBYZERO);
				}
#ifdef CCM_TEST_CORRECTION_MXCSR
				const auto saved  = _mm_getcsr();
				const auto active = preset ? saved | _MM_FLUSH_ZERO_ON | _MM_DENORMALS_ZERO_ON : saved;
				if (preset)
				{
					_mm_setcsr(active);
				}
#endif
				errno = preset ? EDOM : 0;

				const volatile T observed = evaluate();
				const T got				  = observed;

				const int err	 = errno;
				const int raised = std::fetestexcept(FE_INEXACT | FE_UNDERFLOW | FE_OVERFLOW | FE_DIVBYZERO | FE_INVALID);
#ifdef CCM_TEST_CORRECTION_MXCSR
				if (preset)
				{
					const auto altered = (_mm_getcsr() ^ active) & ~static_cast<unsigned>(_MM_EXCEPT_MASK);
					_mm_setcsr(saved);
					if (altered)
					{
						++wrong;
						std::printf("p%d mode %x changed MXCSR bits %x\n", L::digits, mode, altered);
					}
				}
#endif
				++cases;
				if ((status || got != expected || std::signbit(got) != std::signbit(expected) || raised != (want | (preset ? FE_DIVBYZERO : 0)) ||
					 err != (preset ? EDOM : want_error)) &&
					++wrong <= 12)
				{
					std::printf("p%d %a dir %d mode %x got %a expected %a flags %x/%x errno %d/%d\n",
								L::digits,
								double(x),
								int(direction.is_neg()),
								mode,
								double(got),
								double(expected),
								raised,
								want | (preset ? FE_DIVBYZERO : 0),
								err,
								preset ? EDOM : want_error);
				}
			};

			const auto test = [&](T x, Sign direction, bool preset = false)
			{
				volatile T input = x;
				check(x,
					  direction,
					  preset,
					  [&]
					  {
						  return round_with_small_correction(static_cast<T>(input), direction);
					  });
			};

			const auto both = [&](T x)
			{
				for (T y : {x, -x})
				{
					test(y, Sign::POS);
					test(y, Sign::NEG);
				}
			};

			std::mt19937_64 gen(0x53544550U);

			for (int e = L::min_exponent - 1; e < L::max_exponent; ++e)
			{
				const T x = std::ldexp(T(1), e);
				both(x);
				both(std::nextafter(x, T(0)));
				both(std::nextafter(x, L::max()));
				const T fraction = std::ldexp(static_cast<T>(gen() >> (65 - L::digits)), 1 - L::digits);
				both(x * (1 + fraction));
			}

			for (T x : {T(0), L::denorm_min(), T(2) * L::denorm_min(), L::max()})
			{
				both(x);
			}

			const T first = std::ldexp(L::min(), L::digits + 2);

			for (T x : {first, std::nextafter(first, T(1)), T(1), std::nextafter(T(4), T(0))})
			{
				for (T y : {x, -x})
				{
					for (Sign sign : {Sign::POS, Sign::NEG})
					{
						test(y, sign, true);
					}
				}
			}

			check(T{1},
				  Sign::NEG,
				  false,
				  []
				  {
					  return round_with_small_correction(T{1}, Sign::NEG);
				  });
		}

		std::printf("small correction p=%d cases=%llu wrong=%llu\n", L::digits, static_cast<unsigned long long>(cases), static_cast<unsigned long long>(wrong));
		return std::fesetround(FE_TONEAREST) == 0 && wrong == 0;
	}
} // namespace

int main()
{
	const bool f = run<float>();
	return run<double>() && f ? 0 : 1;
}

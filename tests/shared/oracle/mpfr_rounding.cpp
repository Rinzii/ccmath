// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "mpfr_scalar.hpp"

#include <ccmath/math/fmanip/modf.hpp>
#include <ccmath/math/nearest/ceil.hpp>
#include <ccmath/math/nearest/floor.hpp>
#include <ccmath/math/nearest/nearbyint.hpp>
#include <ccmath/math/nearest/rint.hpp>
#include <ccmath/math/nearest/round.hpp>
#include <ccmath/math/nearest/trunc.hpp>

#include <cerrno>
#include <cfenv>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <limits>
#include <random>
#include <type_traits>
#if defined(__SSE2__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)
	#include <emmintrin.h>
	#define CCM_TEST_ROUND_MXCSR
#endif
#ifndef CCM_TEST_ROUND_TRIALS
	#define CCM_TEST_ROUND_TRIALS 4096
#endif

namespace
{
	using namespace ccm::test::oracle;

#if defined(CCM_CONFIG_HAS_FENV) && !defined(CCM_MATH_HAS_NO_EXCEPT)
	constexpr bool reports = true;
#else
	constexpr bool reports = false;
#endif

	template <class T>
	bool check_rounding()
	{
		using L			 = std::numeric_limits<T>;
		using U			 = std::conditional_t<sizeof(T) == 4, std::uint32_t, std::uint64_t>;
		constexpr int p	 = L::digits;
		constexpr U unit = U(1) << (p - 1), sign = U(1) << (sizeof(T) * 8 - 1);
		constexpr U one = U(L::max_exponent - 1) * unit, inf = sign - unit, quiet = unit >> 1;
		const auto raw = [](T x)
		{
			U b;
			std::memcpy(&b, &x, sizeof(b));
			return b;
		};

		mpfr_scratch<2> ref;
		ref.ensure(p);
		constexpr const char * names[]{"floor", "ceil", "trunc", "round", "nearbyint", "rint", "modf"};
		unsigned failed[7]{};

		for (const int mode : {FE_TONEAREST, FE_DOWNWARD, FE_UPWARD, FE_TOWARDZERO})
		{
			if (std::fesetround(mode))
			{
				return false;
			}
#if !defined(CCM_CONFIG_HAS_FENV) || defined(CCM_MATH_HAS_ASSUME_ROUND_NEAREST_ONLY)
			// CCM_MATH_NO_EXCEPT alone still honors the host rounding mode.
			constexpr auto rnd = MPFR_RNDN;
#else
			const auto rnd = fe_to_mpfr_rounding(mode);
#endif
			std::mt19937_64 gen(0x9385a4beeULL);
			unsigned count	= 0;
			const auto test = [&](U w, bool flush = false)
			{
				T x;
				std::memcpy(&x, &w, sizeof(w));
				const U a			 = w & ~sign;
				const bool nan		 = a > inf;
				const bool signaling = nan && !(w & quiet);
				if (a < inf)
				{
					mpfr_set_scalar(ref.in[0], x);
				}

				U whole = w;

				for (int op = 0; op < 7; ++op)
				{
					U expected = w;
					if (nan)
					{
						expected |= quiet;
					}
					else if (a == inf)
					{
						expected = op == 6 ? w & sign : w;
					}
					else
					{
						switch (op)
						{
						case 0 : mpfr_floor(ref.out, ref.in[0]); break;
						case 1 : mpfr_ceil(ref.out, ref.in[0]); break;
						case 2 : mpfr_trunc(ref.out, ref.in[0]); break;
						case 3 : mpfr_round(ref.out, ref.in[0]); break;
						case 6 : mpfr_frac(ref.out, ref.in[0], rnd); break;
						default: mpfr_rint(ref.out, ref.in[0], rnd); break;
						}
						expected = raw(mpfr_get_scalar<T>(ref.out, rnd));
					}

					if (op == 2)
					{
						whole = expected;
					}

					const bool inexact = op == 5 && a < inf && expected != w;
					std::feclearexcept(FE_ALL_EXCEPT);
					if (count & 1U)
					{
						std::feraiseexcept(FE_DIVBYZERO);
					}

					const auto initial = std::fetestexcept(FE_ALL_EXCEPT);
					errno			   = 37;
#ifdef CCM_TEST_ROUND_MXCSR
					const auto saved = _mm_getcsr();
					if (flush)
					{
						_mm_setcsr(saved | 0x8040U);
					}
#endif
					volatile T in = x;
					T ipart{};
					volatile T actual{};
					switch (op)
					{
					case 0: actual = ccm::floor(in); break;
					case 1: actual = ccm::ceil(in); break;
					case 2: actual = ccm::trunc(in); break;
					case 3: actual = ccm::round(in); break;
					case 4: actual = ccm::nearbyint(in); break;
					case 5: actual = ccm::rint(in); break;
					case 6: actual = ccm::modf(T(in), &ipart); break;
					}
					const auto code	 = errno;
					const auto flags = std::fetestexcept(FE_ALL_EXCEPT);
#ifdef CCM_TEST_ROUND_MXCSR
					if (flush)
					{
						_mm_setcsr(saved);
					}
#endif
					const int wanted = initial | (inexact ? FE_INEXACT : 0) | (reports && signaling ? FE_INVALID : 0);
					const bool lost	 = (flags & initial) != initial;
					const bool bad	 = (flags & ~wanted) != 0 || lost || (reports && wanted != flags);
					if ((raw(actual) != expected || bad || code != 37 || (op == 6 && raw(ipart) != whole)) && ++failed[op] <= 2)
					{
						std::printf("%s input=%llx p=%d mode=%x flush=%d got=%llx expected=%llx flags=%x/%x errno=%d\n",
									names[op],
									static_cast<unsigned long long>(w),
									p,
									mode,
									int(flush),
									static_cast<unsigned long long>(raw(actual)),
									static_cast<unsigned long long>(expected),
									flags,
									wanted,
									code);
					}

					++count;
				}
			};

			for (U s : {U(0), sign})
			{
				for (bool flush : {true, false})
				{
					for (U w : {U(0), U(1), U(2), unit / 2, unit - 1, unit, unit + 1, inf - unit, inf - 1, inf, inf + 1, inf + quiet, inf + quiet + U(5)})
					{
						test(s | w, flush);
					}
				}

				for (int e = 0; e < p; ++e)
				{
					const U base = one + U(e) * unit;
					const U half = unit >> (e + 1);

					for (U center : {base,
									 base + half,
									 base + 2 * half,
									 base + 3 * half,
									 base + unit - half,
									 base + unit / 2,
									 base + unit / 2 + half,
									 base + unit / 2 + 2 * half,
									 base + unit / 2 + 3 * half,
									 base + unit - half * 3})
					{
						for (U word : {center - 1, center, center + 1})
						{
							test(s | word);
						}
					}
				}
			}

			for (int i = 0; i < CCM_TEST_ROUND_TRIALS; ++i)
			{
				const U r = U(gen());
				test(r, (i % 2) == 0);
				test((r & (sign | (unit - 1))) | (U(L::max_exponent - 4 + int(gen() % (p + 6))) * unit));
			}

			std::printf("rounding p=%d mode=%x, %u comparisons, cumulative failures", p, mode, count);

			for (unsigned f : failed)
			{
				std::printf(" %u", f);
			}

			std::puts("");
		}

		unsigned failures = 0;

		for (auto f : failed)
		{
			failures += f;
		}

		return std::fesetround(FE_TONEAREST) == 0 && failures == 0;
	}
} // namespace

int main()
{
	const bool ok = check_rounding<float>();
	return check_rounding<double>() && ok ? 0 : 1;
}

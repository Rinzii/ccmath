// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "mpfr_scalar.hpp"

#include <ccmath/math/basic/fma.hpp>

#include <cerrno>
#include <cfenv>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <limits>
#include <random>
#include <type_traits>
#if (defined(__SSE2__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2))
	#include <emmintrin.h>
	#define CCM_TEST_FMA_MXCSR
#endif
#ifndef CCM_TEST_FMA_COMMON_TRIALS
	#define CCM_TEST_FMA_COMMON_TRIALS 8192
#endif
static_assert(ccm::fma(1.0 + 0x1p-30, 1.0 - 0x1p-30, -1.0) == -0x1p-60);
static_assert(ccm::fma(1.0F + 0x1p-16F, 1.0F - 0x1p-16F, -1.0F) == -0x1p-32F);

namespace
{
	using namespace ccm::test::oracle;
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
	template <class T>
	bool check_triples()
	{
		using L				 = std::numeric_limits<T>;
		using U				 = std::conditional_t<sizeof(T) == 4, std::uint32_t, std::uint64_t>;
		constexpr int p		 = L::digits;
		constexpr int radius = p == 24 ? 32 : 128;
		constexpr U unit	 = U(1) << (p - 1);
		constexpr U sign	 = U(1) << (sizeof(T) * 8 - 1);
		const auto bits		 = [](T x)
		{
			U b;
			std::memcpy(&b, &x, sizeof(b));
			return b;
		};

		mpfr_scratch<3> ref;
		ref.ensure(p);
		const auto old_min = mpfr_get_emin(), old_max = mpfr_get_emax();
		if (mpfr_set_emax(L::max_exponent))
		{
			return false;
		}

		if (mpfr_set_emin(L::min_exponent - p + 1))
		{
			return false;
		}

		unsigned failures = 0;

		for (int mode : {FE_TONEAREST, FE_DOWNWARD, FE_UPWARD, FE_TOWARDZERO})
		{
			if (std::fesetround(mode))
			{
				return false;
			}

			const auto rnd = fe_to_mpfr_rounding(mode);
			std::mt19937_64 gen(0xa71f731b);
			unsigned count	  = 0;
			const auto number = [&](int e)
			{
				const auto word = static_cast<U>((U(gen()) & (sign | (unit - 1))) | U(e + L::max_exponent - 1) * unit);
				T result;
				std::memcpy(&result, &word, sizeof(word));
				return result;
			};

			const auto test = [&](T x, T y, T z, bool flush = false)
			{
				mpfr_set_scalar(ref.in[0], x);
				mpfr_set_scalar(ref.in[1], y);
				mpfr_set_scalar(ref.in[2], z);
				mpfr_clear_flags();
				const int status	= mpfr_fma(ref.out, ref.in[0], ref.in[1], ref.in[2], rnd);
				const bool overflow = mpfr_overflow_p() != 0;

				// Tininess on x86 uses precision p before imposing the subnormal grid.
				bool tiny = mpfr_zero_p(ref.out) != 0 || (mpfr_number_p(ref.out) && mpfr_get_exp(ref.out) < L::min_exponent);
#if defined(__arm__) || defined(__aarch64__) || defined(_M_ARM64)
				// ARM also signals underflow for a tiny value rounded up to the smallest normal.
				if (status * mpfr_sgn(ref.out) > 0 && mpfr_cmp_d(ref.out, mpfr_sgn(ref.out) > 0 ? L::min() : -L::min()) == 0)
				{
					tiny = true;
				}
#endif
				const bool exact = mpfr_subnormalize(ref.out, status, rnd) == 0;
				const T expected = mpfr_get_scalar<T>(ref.out, MPFR_RNDN);
				volatile T a = x, b = y, c = z;
				std::feclearexcept(FE_ALL_EXCEPT);
				if ((count & 1U) != 0)
				{
					std::feraiseexcept(FE_DIVBYZERO);
				}

				const auto initial = std::fetestexcept(FE_ALL_EXCEPT);
				errno			   = 37;
#ifdef CCM_TEST_FMA_MXCSR
				const auto csr = _mm_getcsr();
				if (flush)
				{
					_mm_setcsr(csr | 0x8040U);
				}
#endif
				volatile T value = ccm::fma(a, b, c);
				const int code	 = errno;
				const int flags	 = std::fetestexcept(FE_ALL_EXCEPT);
#ifdef CCM_TEST_FMA_MXCSR
				if (flush)
				{
					_mm_setcsr(csr);
				}
#endif
				const T got = value;
				int wanted	= initial | (exact ? 0 : FE_INEXACT);
				if (!exact && tiny)
				{
					wanted |= FE_UNDERFLOW;
				}

				if (overflow)
				{
					wanted |= FE_OVERFLOW;
				}

				const bool range	= overflow || (!exact && std::abs(expected) < L::min());
				const int want_code = writes_errno && range ? ERANGE : 37;

				// Disabling explicit reporting still lets native arithmetic set flags.
				const bool bad_flags = reports ? flags != wanted : (((flags & ~wanted) != 0) || ((flags & initial) != initial));
				if ((bits(got) != bits(expected) || bad_flags || code != want_code) && ++failures <= 12)
				{
					std::printf("fma(%a,%a,%a) p=%d mode=%x flush=%d got=%a expected=%a flags=%x/%x errno=%d/%d\n",
								double(x),
								double(y),
								double(z),
								p,
								mode,
								int(flush),
								double(got),
								double(expected),
								flags,
								wanted,
								code,
								want_code);
				}

				++count;
			};

			for (T s : {T(1), T(-1)})
			{
				const T odd = s * (T(1) + L::epsilon());

				// Exactly halfway and an increment smaller than a binary64 ulp.
				for (int k : {-8, 0, 8, 16, 24, 30})
				{
					const auto x = std::ldexp(odd, k), y = std::ldexp(T(1.5), k);
					test(x, y, T(0));

					for (int j : {-32, -31, -26, -25, -24, -22, 0})
					{
						test(x, y, std::ldexp(T(1), j));
						test(x, y, -std::ldexp(T(1), j));
					}
				}

				for (int k : {-radius - 1, -radius, -radius + 1, -4, -1, 0, 1, 4, radius - 2, radius - 1, radius})
				{
					T x = std::ldexp(s, k);
					test(x, std::ldexp(T(1), -k), -s);
					test(x, std::ldexp(T(1) + L::epsilon(), -k), -s);
				}

				for (int j = -41; j <= 20; ++j)
				{
					const T z = std::ldexp(T(1), j);
					test(s, T(1), -z);
					test(s, T(1), z);
					test(-s * (T(1) + L::epsilon()), T(1) - L::epsilon(), s * z);
				}

				for (bool flush : {false, true})
				{
					test(s * L::min(), T(0.5), T(0), flush);
					test(s * L::max(), T(2), T(0), flush);
					test(s * L::max(), T(2), -s * L::max(), flush);

					for (T t : {T(1), std::nextafter(T(1), T(0)), T(1) + L::epsilon(), T(0.5), std::nextafter(T(0.5), T(1))})
					{
						test(s * L::min(), t, T(0), flush);
						test(s * L::min(), t, s * L::denorm_min(), flush);
						test(s * L::min(), t, -s * L::denorm_min(), flush);
						test(s * L::max(), t, s * L::denorm_min(), flush);
					}

					for (T f : {s * L::denorm_min(), s * std::nextafter(L::min(), T(0))})
					{
						test(s, T(1), f, flush);
						test(f, L::max(), T(1), flush);
						test(L::max(), f, T(-1), flush);
						test(f, T(1), T(0), flush);
						test(f, T(0.5), T(0), flush);
					}
				}
			}

			for (int gap = -114; gap <= 84; ++gap)
			{
				const T z = std::ldexp(T(1), gap);

				for (T y : {T(1), T(1) + L::epsilon(), std::nextafter(T(2), T(0))})
				{
					for (T f : {T(1), std::nextafter(T(2), T(0))})
					{
						test(f, y, -z * y);
						test(f, y, z * y);
						test(-f, y, z * y);
					}
				}
			}

			const auto random_finite = [&]()
			{
				U word;

				do
				{
					word = U(gen());
				} while ((word & ~sign) >= U(2 * L::max_exponent - 1) * unit);

				T f;
				std::memcpy(&f, &word, sizeof(word));
				return f;
			};

			for (unsigned j = 0; j < CCM_TEST_FMA_COMMON_TRIALS; ++j)
			{
				for (int n = 0; n < 4; ++n)
				{
					const T a = random_finite(), b = random_finite(), c = random_finite();
					test(a, b, c, n == 0);
				}

				const int ex = int(gen() % (2 * radius + 2)) - radius - 1;
				const int ey = int(gen() % (2 * radius + 2)) - radius - 1;
				const int ez = ex + ey + int(gen() % 64) - 42;
				const T x = number(ex), y = number(ey);
				test(x, y, number(ez));
				test(x, y, -(x * y));
				test(x, y, number(ex + ey));
				test(x, y, number(ex + ey - p));
				const T a = number(int(gen() % 8) - 4), b = number(int(gen() % 8) - 4), c = number(int(gen() % 8) - 4);
				test(a, b, c);
			}

			std::printf("fma p=%d mode=%x, %u comparisons, %u cumulative failures\n", p, mode, count, failures);
		}

		return mpfr_set_emax(old_max) == 0 && mpfr_set_emin(old_min) == 0 && std::fesetround(FE_TONEAREST) == 0 && failures == 0;
	}
} // namespace

int main()
{
	const bool first = check_triples<float>();
	return check_triples<double>() && first ? 0 : 1;
}

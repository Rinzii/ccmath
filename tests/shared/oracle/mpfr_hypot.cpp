// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "mpfr_scalar.hpp"

#include <ccmath/math/power/hypot.hpp>

#include <cerrno>
#include <cfenv>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <limits>
#include <random>
#include <vector>

#if defined(__SSE2__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)
	#include <emmintrin.h>
	#define CCM_TEST_HYPOT_SSE2 1
#endif

#ifndef CCM_TEST_HYPOT_TRIALS
	#define CCM_TEST_HYPOT_TRIALS 8192
#endif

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

	template <typename T>
	struct Sample
	{
		T x, y, z = T(0);
		bool triple = false;
	};

	template <typename T>
	std::vector<Sample<T>> samples()
	{
		using L				 = std::numeric_limits<T>;
		constexpr int p		 = L::digits;
		constexpr int top	 = L::max_exponent - 1;
		constexpr int bottom = L::min_exponent - 1;
		std::vector<Sample<T>> inputs;
		auto both = [&](T a, T b)
		{
			inputs.push_back({a, -b});
			inputs.push_back({-b, a});
		};

		const T u = L::denorm_min(), v = L::min(), m = L::max();

		for (T a : {T(0), u, u * 3, v / 2, v - u, v, v + u, v * 2, v * 4, T(1), m / 4, m / 2, m})
		{
			for (T b : {T(0), u, u * 4, v / 2, v - u, v, T(1), m / 4, m / 2, m})
			{
				both(a, b);
			}
		}

		for (int k : {bottom - p + 1, bottom - p / 2, bottom - 1, bottom, bottom + 1, bottom + p, bottom / 2, -32, -16, -12, -8, -4, 0, 4, 8, 12, 16, 32,
					  top / 2,		  top - 2,		  top - 1,	  top})
		{
			T a = std::ldexp(T(1), k);

			for (int gap : {0, 1, (p + 1) / 2, (p + 2) / 2, (p + 3) / 2, p - 1, p, p + 1})
			{
				T b = std::ldexp(a, -gap);

				for (T x : {std::nextafter(a, T(0)), a, std::nextafter(a, m)})
				{
					for (T y : {std::nextafter(b, T(0)), b, std::nextafter(b, m)})
					{
						both(x, y);
					}
				}
			}
		}

		std::mt19937_64 rng{0x8f57d3};
		auto sig = [&]()
		{
			return T(1) + std::generate_canonical<T, p>(rng);
		};

		auto random_e = [&]()
		{
			return bottom + int(rng() % (top - bottom));
		};

		for (unsigned i = 0; i < CCM_TEST_HYPOT_TRIALS; ++i)
		{
			const int e = random_e();
			const T a = sig(), b = sig();
			both(a, b);
			both(std::ldexp(a, e), std::ldexp(b, e - int(rng() % (p + 3))));
			both(std::ldexp(a, e), std::ldexp(b, random_e()));
			if (i % 8 == 0)
			{
				both(std::ldexp(a, top - int(rng() % 3)), std::ldexp(b, top - int(rng() % 4)));
				both(std::ldexp(a, bottom - 1), std::ldexp(b, bottom - 1 - int(rng() % p)));
			}
		}

		// These multiples of the smallest subnormal straddle both tininess thresholds.
		for (unsigned i = 1; i < 40; ++i)
		{
			const T y = std::ldexp(u, (p - 1) / 2 - 4) * T(i);
			both(v - u, y);
			inputs.push_back({v - u, y, u, true});
		}

		// These squares force carries into the next root block.
		for (int e = 0; e < p - 3; ++e)
		{
			const T scale = std::ldexp(u, e);
			const T a = T(3) * scale, b = T(4) * scale;

			for (T x : {a - u, a, a + u})
			{
				for (T y : {b - u, b, b + u})
				{
					both(x, y);
					inputs.push_back({x, y, T(12) * scale, true});
				}
			}
		}

		const auto count = inputs.size();

		for (unsigned i = 0; i < count; i += 4)
		{
			const auto item = inputs[i];
			const auto prev = inputs[(i + 29) % count];
			inputs.push_back({item.x, item.y, prev.y, true});
			inputs.push_back({item.y, item.x, item.y, true});
			inputs.push_back({item.x, T(0), item.y, true});
			inputs.push_back({-item.x, item.y, u, true});
		}

		return inputs;
	}

	template <typename T>
#if defined(_MSC_VER)
	__declspec(noinline)
#elif defined(__GNUC__) || defined(__clang__)
	__attribute__((noinline))
#endif
	T length(const Sample<T> & s)
	{
		return s.triple ? ccm::hypot(s.x, s.y, s.z) : ccm::hypot(s.x, s.y);
	}

	template <typename T>
	unsigned distance(T a, T b)
	{
		if (!(a >= 0) || std::signbit(a))
		{
			return 99;
		}

		for (unsigned j = 0; j <= 4; ++j)
		{
			if (a == b)
			{
				return j;
			}

			if (!std::isfinite(a) || !std::isfinite(b))
			{
				break;
			}

			a = std::nextafter(a, b);
		}

		return 99;
	}

	template <typename T>
	bool check()
	{
		using L = std::numeric_limits<T>;
		if (std::fesetround(FE_TONEAREST))
		{
			return false;
		}

		const auto inputs = samples<T>();
		mpfr_scratch<2> ref;
		ref.ensure(L::digits);
		mpfr_scratch<3> wide;
		wide.ensure(2 * L::digits);
		mpfr_set_prec(wide.out, 2 * (L::max_exponent - L::min_exponent + L::digits) + 2);
		const auto old_min = mpfr_get_emin(), old_max = mpfr_get_emax();
		if (mpfr_set_emin(L::min_exponent - L::digits + 1) || mpfr_set_emax(L::max_exponent))
		{
			return false;
		}

		unsigned long long total = 0;
		unsigned long long bad[2]{};

		for (int mode : {FE_TONEAREST, FE_UPWARD, FE_DOWNWARD, FE_TOWARDZERO})
		{
			if (std::fesetround(mode))
			{
				return false;
			}

			const auto rnd = fe_to_mpfr_rounding(mode);
			unsigned worst[2]{};
			unsigned long long mismatch[2]{};

			for (auto v : inputs)
			{
				mpfr_clear_flags();
				int cmp;
				if (v.triple)
				{
					if (mpfr_set_emin(old_min) || mpfr_set_emax(old_max))
					{
						return false;
					}

					mpfr_ptr squares[]{wide.in[0], wide.in[1], wide.in[2]};
					mpfr_set_scalar(squares[0], v.x);
					mpfr_set_scalar(squares[1], v.y);
					mpfr_set_scalar(squares[2], v.z);

					for (auto term : squares)
					{
						if (mpfr_sqr(term, term, MPFR_RNDN))
						{
							return false;
						}
					}

					if (mpfr_sum(wide.out, squares, 3, MPFR_RNDN))
					{
						return false;
					}

					cmp = mpfr_sqrt(ref.out, wide.out, rnd);
					if (mpfr_set_emin(L::min_exponent - L::digits + 1) || mpfr_set_emax(L::max_exponent))
					{
						return false;
					}

					cmp = mpfr_check_range(ref.out, cmp, rnd);
				}
				else
				{
					mpfr_set_scalar(ref.in[0], v.x);
					mpfr_set_scalar(ref.in[1], v.y);
					cmp = mpfr_hypot(ref.out, ref.in[0], ref.in[1], rnd);
				}

				bool tiny_round = mpfr_number_p(ref.out) && !mpfr_zero_p(ref.out) && mpfr_get_exp(ref.out) < L::min_exponent;
#if defined(__arm__) || defined(__aarch64__) || defined(_M_ARM64)
				if constexpr (sizeof(T) <= sizeof(double) || L::tinyness_before)
				{
					if (cmp > 0 && mpfr_regular_p(ref.out) && mpfr_get_exp(ref.out) == L::min_exponent && mpfr_min_prec(ref.out) == 1)
					{
						tiny_round = true;
					}
				}
#endif
				const bool inexact	 = mpfr_subnormalize(ref.out, cmp, rnd) != 0;
				const bool overflow	 = mpfr_overflow_p() != 0;
				const T expected	 = mpfr_get_scalar<T>(ref.out, rnd);
				const bool underflow = inexact && expected < L::min();
				const bool axis		 = (v.x != 0) + (v.y != 0) + (v.z != 0) <= 1;
				const bool range	 = (std::abs(v.x) >= L::max() / 4 || std::abs(v.y) >= L::max() / 4 || std::abs(v.z) >= L::max() / 4 ||
										(std::abs(v.x) < L::min() && std::abs(v.y) < L::min() && std::abs(v.z) < L::min()));
				const unsigned limit = range || axis ? 0U : (mode == FE_TONEAREST ? 2U : 3U);
				int rounds			 = 1;
#ifdef CCM_TEST_HYPOT_SSE2
				const bool tiny = std::abs(v.x) < L::min() || std::abs(v.y) < L::min() || (v.triple && std::abs(v.z) < L::min());
				if (tiny && L::digits <= 53)
				{
					rounds = 2;
				}
#endif
				for (int flush = 0; flush < rounds; ++flush)
				{
					std::feclearexcept(FE_ALL_EXCEPT);
					std::feraiseexcept(FE_DIVBYZERO);
					errno = 0;
#ifdef CCM_TEST_HYPOT_SSE2
					const auto old = _mm_getcsr();
					if (flush)
					{
						_mm_setcsr(old | 0x8040U);
					}
#endif
					const T actual	= length(v);
					const int code	= errno;
					const int flags = std::fetestexcept(FE_ALL_EXCEPT);
#ifdef CCM_TEST_HYPOT_SSE2
					_mm_setcsr(old);
#endif
					const unsigned ulp = distance(actual, expected);
					if (ulp > worst[flush])
					{
						worst[flush] = ulp;
					}

					mismatch[flush] += ulp != 0;
					const int range_flag = overflow ? FE_OVERFLOW : (tiny_round && inexact) ? FE_UNDERFLOW : 0;
					const bool error	 = (flags & ~FE_INEXACT) != (FE_DIVBYZERO | (reports ? range_flag : 0)) ||
										   ((axis || range) && reports && (bool(flags & FE_INEXACT) != inexact)) ||
										   code != (((overflow || underflow) && writes_errno) ? ERANGE : 0);
					if ((ulp > limit || error) && ++bad[flush] <= 6)
					{
						std::printf("bad p=%d mode=%x flush=%d %La %La %La three=%d got=%La want=%La ulp=%u err=%d flags=%x range=%x inexact=%d\n",
									L::digits,
									mode,
									flush,
									static_cast<long double>(v.x),
									static_cast<long double>(v.y),
									static_cast<long double>(v.z),
									int(v.triple),
									static_cast<long double>(actual),
									static_cast<long double>(expected),
									ulp,
									code,
									flags,
									range_flag,
									int(inexact));
					}

					++total;
				}
			}

			std::printf("hypot p=%d mode=%x max=%u/%u ULP mismatch=%llu/%llu\n", L::digits, mode, worst[0], worst[1], mismatch[0], mismatch[1]);
		}

		if (mpfr_set_emin(old_min) || mpfr_set_emax(old_max))
		{
			return false;
		}

		std::printf("hypot p=%d comparisons=%llu failures=%llu/%llu\n", L::digits, total, bad[0], bad[1]);
		return !(bad[0] || bad[1]);
	}
} // namespace

int main()
{
	const auto mode = std::fegetround();
	bool ok			= check<float>();
	ok				= check<double>() && ok;
	if constexpr (std::numeric_limits<long double>::digits > 53)
	{
		ok = check<long double>() && ok;
	}

	if (std::fesetround(mode))
	{
		return 2;
	}

	return ok ? 0 : 1;
}

// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "mpfr_scalar.hpp"

#include <ccmath/math/misc/erf.hpp>
#include <ccmath/math/misc/erfc.hpp>

#include <cerrno>
#include <cfenv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <limits>
#include <random>
#include <type_traits>

namespace
{
	using namespace ccm::test::oracle;
	static_assert(ccm::erf(0) == 0 && ccm::erfc(0) == 1);
	static_assert(ccm::erf(0.25) > 0.27632 && ccm::erf(0.25) < 0.27633);
	static_assert(ccm::erf(1) > 0.8427 && ccm::erff(1) < 0.84271f);
	static_assert(ccm::erfc(1) > 0.15729 && ccm::erfcf(1) < 0.15731f);
	static_assert(ccm::erfc(4) > 1.5417e-8 && ccm::erfc(4) < 1.5418e-8);
#ifdef CCMATH_HAS_PERMISSIVE_ERRNO_CONSTANTS
	static_assert(ccm::erfc(28) == 0);
#endif
#ifndef CCM_TEST_ERF_TRIALS
	#define CCM_TEST_ERF_TRIALS 4096
#endif
	template <class T>
	bool gaussian(unsigned trials)
	{
		using L = std::numeric_limits<T>;
		using U = std::conditional_t<sizeof(T) == 4, std::uint32_t, std::uint64_t>;
		mpfr_scratch<1> ref;
		ref.ensure(L::digits);
		const auto old_emin = mpfr_get_emin();
		if (mpfr_set_emin(L::min_exponent - L::digits + 1))
		{
			return false;
		}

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
		std::size_t failure = 0;

		for (int mode : {FE_TONEAREST, FE_DOWNWARD, FE_UPWARD, FE_TOWARDZERO})
		{
			if (std::fesetround(mode))
			{
				return false;
			}

			const auto rnd = fe_to_mpfr_rounding(mode);
			std::size_t counts[2][9]{};

			// ULP distances for binary64 need 64 bits even on a 32-bit host.
			unsigned long long max_error[2]{};
			const auto check = [&](T x)
			{
				mpfr_set_scalar(ref.in[0], x);

				for (int c = 0; c < 2; ++c)
				{
					const int status = c ? mpfr_erfc(ref.out, ref.in[0], rnd) : mpfr_erf(ref.out, ref.in[0], rnd);
					mpfr_subnormalize(ref.out, status, rnd);
					const auto expected = mpfr_get_scalar<T>(ref.out, MPFR_RNDN);
					volatile T v		= x;
					std::feclearexcept(FE_ALL_EXCEPT);
					errno					= 0;
					const T actual			= c ? ccm::erfc(v) : ccm::erf(v);
					const auto code			= errno;
					const int flags			= std::fetestexcept(FE_ALL_EXCEPT);
					const int bad			= flags & (FE_OVERFLOW | FE_INVALID | FE_DIVBYZERO | FE_UNDERFLOW);
					const bool tiny			= x != 0 && std::abs(actual) < L::min();
					const bool ok_flags		= code == (tiny && writes_errno ? ERANGE : 0) && ((bad & FE_UNDERFLOW) != 0) == (tiny && reports) &&
											  (!(tiny && reports) || (flags & FE_INEXACT) != 0);
					unsigned long long diff = 0;
					if constexpr (L::digits <= 53)
					{
						U lo{}, hi{};
						std::memcpy(&lo, &expected, sizeof(T));
						std::memcpy(&hi, &actual, sizeof(T));
						diff = hi >= lo ? hi - lo : lo - hi;
					}
					else
					{
						T v0 = actual;

						while (v0 != expected && diff < 99)
						{
							v0 = std::nextafter(v0, expected);
							++diff;
						}
					}

					++counts[c][diff > 8 ? 8 : static_cast<unsigned>(diff)];
					if (diff > max_error[c])
					{
						max_error[c] = diff;
					}

					constexpr int limit = 1;
					if ((!ok_flags || diff > limit || std::signbit(expected) != std::signbit(actual) || ((expected == 0) != (actual == 0)) ||
						 (bad & ~FE_UNDERFLOW) || ((code || (bad & FE_UNDERFLOW)) && std::abs(expected) > L::min())) &&
						++failure <= 24)
					{
						std::printf("%s(%La) p=%d mode=%d gave %La wanted %La diff=%llu flags %x errno %d\n",
									c ? "erfc" : "erf",
									static_cast<long double>(x),
									L::digits,
									mode,
									static_cast<long double>(actual),
									static_cast<long double>(expected),
									diff,
									bad,
									code);
					}
				}
			};

			const auto both = [&](T a)
			{
				check(a);
				check(-a);
			};

			const auto around = [&](T a)
			{
				both(a);
				both(std::nextafter(a, T(0)));
				both(std::nextafter(a, L::infinity()));
			};

			for (T a : {T(0), L::denorm_min(), L::min(), std::ldexp(T(1), -L::digits - 2), T(0.5), T(1)})
			{
				around(a);
			}

			for (int j = 0; j <= 256; ++j)
			{
				around(T(j) / T(64));
			}

			for (int j = 0; j <= 8; ++j)
			{
				around(T(4 + j));
			}

			if constexpr (L::digits > 24)
			{
				for (int j = 24; j <= 28; ++j)
				{
					around(T(j));
				}
			}

			if constexpr (L::digits > 53)
			{
				for (int j = 104; j <= 108; ++j)
				{
					around(T(j));
				}
			}

			for (int j = L::min_exponent - L::digits; j <= 0; j += 1 + int(L::digits > 53) * 40)
			{
				both(std::ldexp(T(1), j));
			}

			std::mt19937_64 gen(0x45524643UL);
			constexpr int edge = L::digits == 24 ? 11 : L::digits == 53 ? 28 : 108;

			for (T threshold : {L::min(), L::denorm_min()})
			{
				T lo = 4, hi = edge;

				for (int j = 0; j < L::digits + 8; ++j)
				{
					const T mid = (lo + hi) / 2;
					if (mid == lo || mid == hi)
					{
						break;
					}

					mpfr_set_scalar(ref.in[0], mid);
					const int status = mpfr_erfc(ref.out, ref.in[0], MPFR_RNDN);
					mpfr_subnormalize(ref.out, status, MPFR_RNDN);
					if (mpfr_get_scalar<T>(ref.out, MPFR_RNDN) < threshold)
					{
						hi = mid;
					}
					else
					{
						lo = mid;
					}
				}

				for (int j = 0; j < 8; ++j)
				{
					check(lo);
					check(hi);
					lo = std::nextafter(lo, T(0));
					hi = std::nextafter(hi, L::infinity());
				}
			}

			const auto uniform = [&]()
			{
				return std::ldexp(T(gen() >> 11), -53);
			};

			for (unsigned i = 0; i < trials; ++i)
			{
				switch (i % 5)
				{
				case 0 : check(uniform() - T(0.5)); break;
				case 1 : check((uniform() - T(0.5)) * T(8)); break;
				case 2 : check(uniform() * T(edge)); break;
				case 3 : check(T(edge) - uniform() * T(2)); break;
				default: check(std::ldexp(uniform() - T(0.5), L::min_exponent + int(gen() % (L::digits + 1))));
				}
			}

			for (int k = 0; k < 2; ++k)
			{
				std::printf("%s p=%d mode=%d max=%llu ULP counts [0..8+] ", k ? "erfc" : "erf", L::digits, mode, max_error[k]);

				for (auto n : counts[k])
				{
					std::printf(" %zu", n);
				}

				std::puts("");
			}
		}

		return mpfr_set_emin(old_emin) == 0 && std::fesetround(FE_TONEAREST) == 0 && failure == 0;
	}
} // namespace

int main()
{
	bool ok = gaussian<float>(CCM_TEST_ERF_TRIALS);
	ok		= gaussian<double>(CCM_TEST_ERF_TRIALS) && ok;
	if constexpr (std::numeric_limits<long double>::digits > 53)
	{
		ok = gaussian<long double>(CCM_TEST_ERF_TRIALS) && ok;
	}

	return ok ? 0 : 1;
}

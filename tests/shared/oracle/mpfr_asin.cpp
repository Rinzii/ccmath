// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "mpfr_scalar.hpp"

#include <ccmath/math/trig/acos.hpp>
#include <ccmath/math/trig/asin.hpp>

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

	template <class T>
	bool inverse_angles(unsigned trials)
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

		std::size_t failure = 0;

		for (int mode : {FE_TONEAREST, FE_DOWNWARD, FE_UPWARD, FE_TOWARDZERO})
		{
			if (std::fesetround(mode))
			{
				return false;
			}

			const auto rnd = fe_to_mpfr_rounding(mode);
			std::size_t counts[2][5]{};
			const auto check = [&](T x)
			{
				mpfr_set_scalar(ref.in[0], x);

				for (int cos = 0; cos < 2; ++cos)
				{
					const int status = cos ? mpfr_acos(ref.out, ref.in[0], rnd) : mpfr_asin(ref.out, ref.in[0], rnd);
					mpfr_subnormalize(ref.out, status, rnd);
					const auto expected = mpfr_get_scalar<T>(ref.out, MPFR_RNDN);
					volatile T v		= x;
					std::feclearexcept(FE_ALL_EXCEPT);
					const T actual = cos ? ccm::acos(v) : ccm::asin(v);
					const int bad  = std::fetestexcept(FE_OVERFLOW | FE_INVALID | FE_DIVBYZERO | FE_UNDERFLOW);
					U lo{}, hi{};
					std::memcpy(&lo, &expected, sizeof(T));
					std::memcpy(&hi, &actual, sizeof(T));
					const U diff = hi >= lo ? hi - lo : lo - hi;
					++counts[cos][diff > 4 ? 4 : diff];
					if ((diff > 1 || std::signbit(expected) != std::signbit(actual) || (expected == 0 && actual != expected) || (bad & ~FE_UNDERFLOW) ||
						 ((bad & FE_UNDERFLOW) && std::abs(expected) > L::min())) &&
						++failure <= 12)
					{
						std::printf("%s(%a) p=%d mode=%d gave %a wanted %a flags %x\n",
									cos ? "acos" : "asin",
									double(x),
									L::digits,
									mode,
									double(actual),
									double(expected),
									bad);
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
				both(std::nextafter(a, T(1)));
			};

			for (T a : {T(0), L::denorm_min(), L::min(), std::ldexp(T(1), -(L::digits + 1) / 2), T(0.5), T(1)})
			{
				around(a);
			}

			for (int j = 0; j <= L::digits; ++j)
			{
				around(T(1) - std::ldexp(T(1), -j));
			}

			for (int j = L::min_exponent - L::digits; j <= 0; ++j)
			{
				both(std::ldexp(T(1), j));
			}

			for (int e = 0; e < 8; ++e)
			{
				for (int k = 0; k <= 128; ++k)
				{
					around(T(1) - std::ldexp(T(256 - k), -8 - e));
				}
			}

			if constexpr (L::digits == 53)
			{
				// Truncating to the high word shifts the table index transition away from the arithmetic midpoint.
				for (std::uint64_t j = 0; j < 64; ++j)
				{
					const std::uint64_t word = (0x3fdf8001ULL - (j << 16)) << 32;
					double distance{};
					std::memcpy(&distance, &word, sizeof(word));
					around(1.0 - distance);
				}

				// The half-angle formula missed these by two ulps in round-to-nearest mode.
				for (double a : {0x1.adfffffffffffp-1, 0x1.ae7ffffffffffp-1, 0x1.adc175c2809eep-1})
				{
					around(a);
				}
			}

			std::mt19937_64 gen(0x4153494eUL);

			for (unsigned i = 0; i < trials; ++i)
			{
				const auto u = gen() >> (64 - L::digits);
				const T a	 = std::ldexp(T(u), -L::digits);
				check((gen() & 1) ? a : -a);
				U word = static_cast<U>(gen());
				T bit_pattern;
				std::memcpy(&bit_pattern, &word, sizeof(T));
				if (std::abs(bit_pattern) <= T(1))
				{
					check(bit_pattern);
				}
			}

			for (int k = 0; k < 2; ++k)
			{
				std::printf("%s p=%d mode=%d ULP counts [0 1 2 3 4+] %zu %zu %zu %zu %zu\n",
							k ? "acos" : "asin",
							L::digits,
							mode,
							counts[k][0],
							counts[k][1],
							counts[k][2],
							counts[k][3],
							counts[k][4]);
			}
		}

		return mpfr_set_emin(old_emin) == 0 && std::fesetround(FE_TONEAREST) == 0 && failure == 0;
	}
} // namespace

int main()
{
	const bool small = inverse_angles<float>(16384);
	return inverse_angles<double>(16384) && small ? 0 : 1;
}

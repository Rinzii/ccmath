// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "mpfr_scalar.hpp"

#include <ccmath/math/trig/atan.hpp>
#include <ccmath/math/trig/atan2.hpp>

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
	bool angles(unsigned trials)
	{
		using Limits = std::numeric_limits<T>;
		using Word	 = std::conditional_t<sizeof(T) == 4, std::uint32_t, std::uint64_t>;
		mpfr_scratch<2> ref;
		ref.ensure(Limits::digits);
		const auto old_emin = mpfr_get_emin();
		if (mpfr_set_emin(Limits::min_exponent - Limits::digits + 1) != 0)
		{
			return false;
		}

		std::size_t failures = 0;

		for (int mode : {FE_TONEAREST, FE_DOWNWARD, FE_UPWARD, FE_TOWARDZERO})
		{
			if (std::fesetround(mode) != 0)
			{
				return false;
			}

			const auto rnd			 = fe_to_mpfr_rounding(mode);
			std::size_t counts[2][5] = {};
			const auto check		 = [&](T y, T x, bool binary = true)
			{
				mpfr_set_scalar(ref.in[0], y);
				mpfr_set_scalar(ref.in[1], x);
				int status = binary ? mpfr_atan2(ref.out, ref.in[0], ref.in[1], rnd) : mpfr_atan(ref.out, ref.in[0], rnd);
				mpfr_subnormalize(ref.out, status, rnd);
				const T expected = mpfr_get_scalar<T>(ref.out, MPFR_RNDN);
				volatile T a = y, b = x;
				std::feclearexcept(FE_ALL_EXCEPT);
				const T result = binary ? ccm::atan2(a, b) : ccm::atan(a);

				// Forming the inverse ratio first can overflow or divide by zero for a finite angle.
				const auto bad = std::fetestexcept(FE_INVALID | FE_OVERFLOW | FE_DIVBYZERO | FE_UNDERFLOW);
				Word l{}, r{};
				std::memcpy(&l, &result, sizeof(T));
				std::memcpy(&r, &expected, sizeof(T));
				const Word dist = l < r ? r - l : l - r;
				++counts[binary][dist > 4 ? 4 : dist];
				const Word tolerance = binary && std::abs(expected) <= Limits::min() ? 0 : 1;
				if ((dist > tolerance || std::signbit(expected) != std::signbit(result) || (bad & ~FE_UNDERFLOW) ||
					 ((bad & FE_UNDERFLOW) && std::abs(expected) > Limits::min())) &&
					++failures <= 12)
				{
					std::printf("%s(%a,%a) at precision %d mode %d gave %a wanted %a flags %x\n",
								binary ? "atan2" : "atan",
								double(y),
								double(x),
								Limits::digits,
								mode,
								double(result),
								double(expected),
								bad);
				}
			};

			const auto pair = [&](T y, T x)
			{
				check(y, x);
				check(-y, x);
				check(y, -x);
				check(-y, -x);
			};

			const auto neighborhood = [&](T r)
			{
				for (T p : {std::nextafter(r, -Limits::infinity()), r, std::nextafter(r, Limits::infinity())})
				{
					check(p, T(1), false);
					check(-p, T(1), false);
					pair(p, T(1));
					pair(T(1), p);
				}
			};

			for (unsigned i = 0; i <= 256; ++i)
			{
				neighborhood(T(i) / 256);
				if (i)
				{
					neighborhood(T(256) / T(i));
				}
			}

			// The grid uses binades of 1+|x|.
			for (int e = 0; e < 3; ++e)
			{
				for (unsigned j = 0; j <= 128; ++j)
				{
					neighborhood(std::ldexp(T(1) + T(j) / 128, e) - T(1));
				}
			}

			for (T v : {T(0), Limits::denorm_min(), Limits::min(), Limits::max(), Limits::infinity(), T(0x1p-27), T(0x1p-12), T(0x1p27), T(0x1p55), T(7)})
			{
				neighborhood(v);

				for (T w : {T(0), Limits::denorm_min(), Limits::min(), Limits::max(), Limits::infinity()})
				{
					pair(v, w);
				}
			}

			pair(Limits::min(), T{0.75} / Limits::epsilon());
			pair(Limits::min() * T{1.5}, T{1} / Limits::epsilon());

			if constexpr (Limits::digits == 53)
			{
				for (T v : {T(0x1p-900), std::nextafter(T(0x1p-900), T(1)), std::nextafter(T(0x1p-900), T(0)), T(0x1p900)})
				{
					for (T factor : {T(1), T(1.5), T(3), T(0.49), T(0x1p-52), T(0x1p54)})
					{
						pair(v, factor * v);
						pair(factor * v, v);
					}
				}
			}

			std::mt19937_64 gen(0x4154414eUL);
			auto randomBits = [&]()
			{
				const Word u = static_cast<Word>(gen());
				T a{};
				std::memcpy(&a, &u, sizeof(T));
				return a;
			};

			for (unsigned i = 0; i < trials; ++i)
			{
				const T y = randomBits(), x = randomBits();
				if (std::isfinite(y))
				{
					check(y, T(1), false);
					if (std::isfinite(x))
					{
						check(y, x);
					}
				}

				const T a = static_cast<T>(static_cast<int>(gen() & 0xffffffU) - 0x800000) * T(0x1p-21);
				const T b = static_cast<T>(static_cast<int>(gen() & 0xffffffU) - 0x800000) * T(0x1p-21);
				check(a, T(1), false);
				check(a, b);
			}

			for (unsigned i = 0; i < 2; ++i)
			{
				std::printf("%s p=%d mode=%d ULP counts [0 1 2 3 4+] %zu %zu %zu %zu %zu\n",
							i ? "atan2" : "atan",
							Limits::digits,
							mode,
							counts[i][0],
							counts[i][1],
							counts[i][2],
							counts[i][3],
							counts[i][4]);
			}
		}

		return mpfr_set_emin(old_emin) == 0 && std::fesetround(FE_TONEAREST) == 0 && failures == 0;
	}
} // namespace

int main()
{
	bool f = angles<float>(16384);
	return angles<double>(16384) && f ? 0 : 1;
}

// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "ccmath/math/power/pow.hpp"
#include "mpfr_scalar.hpp"

#include <cerrno>
#include <cfenv>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <limits>
#include <random>
#include <type_traits>

namespace
{
	using namespace ccm::test::oracle;

	template <class T>
	bool powers(unsigned trials)
	{
		constexpr int bits	= std::numeric_limits<T>::digits;
		constexpr int limit = bits == 24 ? 8 : 64;
		mpfr_scratch<2> ref;
		ref.ensure(bits);
		std::uint64_t count = 0, wrong = 0, flags = 0;

		for (const auto mode : {FE_TONEAREST, FE_UPWARD, FE_DOWNWARD, FE_TOWARDZERO})
		{
			if (std::fesetround(mode) != 0)
			{
				return false;
			}

			const auto rnd = fe_to_mpfr_rounding(mode);
			std::mt19937_64 random(0x504f5752);
			const auto mantissa = [&]()
			{
				return T(1) + std::ldexp(static_cast<T>(random() >> (65 - bits)), 1 - bits);
			};

			const auto check = [&](T x, T y)
			{
				mpfr_set_scalar(ref.in[0], x);
				mpfr_set_scalar(ref.in[1], y);
				const bool exact = mpfr_pow(ref.out, ref.in[0], ref.in[1], rnd) == 0;
				const T expected = mpfr_get_scalar<T>(ref.out, rnd);
				volatile T input = x, exponent = y;
				std::feclearexcept(FE_ALL_EXCEPT);
				errno		   = 0;
				const T actual = ccm::pow(input, exponent);
				++count;
				const int raised = std::fetestexcept(FE_ALL_EXCEPT);
				if (actual != expected && ++wrong <= 8)
				{
					std::printf("p=%d mode=%d pow(%a,%a) gave %a wanted %a\n",
								bits,
								mode,
								static_cast<double>(x),
								static_cast<double>(y),
								static_cast<double>(actual),
								static_cast<double>(expected));
				}

				if ((errno || (raised & (FE_DIVBYZERO | FE_INVALID | FE_UNDERFLOW | FE_OVERFLOW)) || (exact == ((raised & FE_INEXACT) != 0))) && ++flags <= 8)
				{
					std::printf("p=%d mode=%d pow(%a,%a) exact=%d flags=%x errno=%d\n",
								bits,
								mode,
								static_cast<double>(x),
								static_cast<double>(y),
								exact,
								raised,
								errno);
				}
			};

			const auto group = [&](T x)
			{
				for (T exponent : {T(1), T(-1), T(2), T(0.5), T(3), T(4), T(10), T(-2), T(-3), T(1.5), T(-0.5)})
				{
					check(x, exponent);
					if (exponent != T(1.5) && exponent != T(-0.5) && exponent != T(0.5))
					{
						check(-x, exponent);
					}
				}
			};

			for (int j = -limit; j <= limit; ++j)
			{
				const T x = std::ldexp(T(1), j);
				group(x);
				group(std::nextafter(x, T(0)));
				group(std::nextafter(x, T(2) * x));
			}

			for (T x : {T(1.5), T(2.25), T(3), T(4), T(6.25), T(0.25), T(0.875), T(0.0625)})
			{
				group(x);
			}

			const auto binary_case = [&](T x, int j)
			{
				const T y = static_cast<T>(j) * T(0.5);
				check(x, y);
				check(x, -y);
				if (j % 2 == 0)
				{
					check(-x, y);
					check(-x, -y);
				}
			};

			for (int j = 3; j <= 128; ++j)
			{
				const T xmin = bits == 24 && j > 20 ? T(0.5) : T(0x1p-8);
				const T xmax = 1 / xmin;

				for (T x : {T(1), T(2), T(0.5), T(1.5), T(1.125), T(1.5625), xmin, xmax, std::nextafter(xmin, T(1)), std::nextafter(xmax, T(1))})
				{
					binary_case(x, j);
				}
			}

			// The low exponent bits distinguish the shortcut from the fallback near a log cell boundary.
			for (unsigned j = 0; j <= 128; ++j)
			{
				const T center = T(1) + T(j) / 128;

				for (T x : {center, std::nextafter(center, T(0)), std::nextafter(center, T(3))})
				{
					for (T y : {std::nextafter(T(0x1p-20), T(1)), std::nextafter(T(8), T(0)), std::nextafter(T(1.5), T(1)), std::nextafter(T(1.5), T(2))})
					{
						check(x * T(0x1p-8), y);
						check(x * T(0x1p7), -y);
					}
				}

				// At base 2, 64*y is exactly halfway between cells.
				const T mid = static_cast<T>(2 * j + 1) / 128;

				for (T y : {mid, std::nextafter(mid, T(0)), std::nextafter(mid, T(3))})
				{
					check(T(2), y);
					check(T(2), -y);
				}
			}

			for (unsigned i = 0; i < trials; ++i)
			{
				const int n		= 3 + static_cast<int>(random() % 126);
				const int bound = bits == 24 && n > 20 ? 1 : 8;
				binary_case(std::ldexp(mantissa(), static_cast<int>(random() % static_cast<unsigned>(2 * bound)) - bound), n);

				const int shift = static_cast<int>(random() % (2 * limit)) - limit;
				group(std::ldexp(mantissa(), shift));
				const T x = std::ldexp(mantissa(), static_cast<int>(random() % 16) - 8);
				const T y = std::ldexp(mantissa(), static_cast<int>(random() % 23) - 20);
				check(x, y);
				check(x, -y);
				const auto near = T(1) + static_cast<T>(static_cast<int>(i % 4096) - 2048) * std::numeric_limits<T>::epsilon();
				check(near, y);
				if constexpr (bits == 53)
				{
					group(static_cast<T>(static_cast<float>(x)));
				}
			}
		}

		std::printf("pow precision %d, %llu cases, %llu wrong, %llu flag mismatches\n",
					bits,
					static_cast<unsigned long long>(count),
					static_cast<unsigned long long>(wrong),
					static_cast<unsigned long long>(flags));
		return std::fesetround(FE_TONEAREST) == 0 && wrong == 0 && flags == 0;
	}
} // namespace

int main()
{
	bool f = powers<float>(4096);
	return powers<double>(4096) && f ? 0 : 1;
}

// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "mpfr_scalar.hpp"

#include <ccmath/math/trig/cos.hpp>
#include <ccmath/math/trig/sin.hpp>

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

#ifndef CCM_TEST_SINCOS_STRIDE
	#define CCM_TEST_SINCOS_STRIDE 3271
#endif
#ifndef CCM_TEST_SINCOS_TRIALS
	#define CCM_TEST_SINCOS_TRIALS 8192
#endif

static_assert(ccm::sin(0.5f) > 0.4794255f && ccm::cos(0.5f) < 0.877583f);
static_assert(ccm::sin(-1.0f) < -0.8414709f && ccm::cos(-1.0f) > 0.5403022f);
static_assert(ccm::sin(0x1p18f) < 0 && ccm::cos(0x1p18f) < 0);

namespace
{
	using namespace ccm::test::oracle;

	template <class T>
	bool check_angles(unsigned stride, unsigned trials)
	{
		using L	   = std::numeric_limits<T>;
		using UInt = std::conditional_t<sizeof(T) == 4, std::uint32_t, std::uint64_t>;
		static_assert(CCM_TEST_SINCOS_STRIDE > 0);
		const auto old_min = mpfr_get_emin();
		if (mpfr_set_emin(L::min_exponent - L::digits + 1))
		{
			return false;
		}

		mpfr_scratch<1> ref, grid;
		ref.ensure(L::digits);
		grid.ensure(256);
		mpfr_const_pi(grid.in[0], MPFR_RNDN);
		mpfr_div_2ui(grid.in[0], grid.in[0], 6, MPFR_RNDN);
		std::size_t failures = 0;

		for (int mode : {FE_TONEAREST, FE_UPWARD, FE_DOWNWARD, FE_TOWARDZERO})
		{
			if (std::fesetround(mode))
			{
				return false;
			}

			const auto rnd = fe_to_mpfr_rounding(mode);
			std::size_t n  = 0, mismatch[2]{};
			UInt worst[2]{};
			auto check = [&](T x)
			{
				mpfr_set_scalar(ref.in[0], x);

				for (unsigned cos = 0; cos < 2; ++cos)
				{
					const int status = cos ? mpfr_cos(ref.out, ref.in[0], rnd) : mpfr_sin(ref.out, ref.in[0], rnd);
					mpfr_subnormalize(ref.out, status, rnd);
					const T expected = mpfr_get_scalar<T>(ref.out, MPFR_RNDN);
					volatile T v	 = x;
					std::feclearexcept(FE_ALL_EXCEPT);
					errno			= 0;
					const T got		= cos ? ccm::cos(v) : ccm::sin(v);
					const int code	= errno;
					const int flags = std::fetestexcept(FE_INVALID | FE_OVERFLOW | FE_UNDERFLOW | FE_DIVBYZERO);
					UInt a{}, b{};
					std::memcpy(&a, &got, sizeof(T));
					std::memcpy(&b, &expected, sizeof(T));
					const UInt distance = a > b ? a - b : b - a;
					if (distance > worst[cos])
					{
						worst[cos] = distance;
					}

					mismatch[cos] += distance != 0;
					const bool tiny = !cos && x != 0 && std::abs(x) <= L::min();
					const bool spur = (flags & ~FE_UNDERFLOW) || ((!tiny) && (code || flags));
					if ((distance > 1 || std::signbit(got) != std::signbit(expected) || (expected == 0) != (got == 0) || spur) && ++failures <= 20)
					{
						std::printf("%s(%a) p=%d mode=%x got %a expected %a diff=%llu flags=%x errno=%d\n",
									cos ? "cos" : "sin",
									double(x),
									L::digits,
									mode,
									double(got),
									double(expected),
									static_cast<unsigned long long>(distance),
									flags,
									code);
					}
				}

				++n;
			};

			auto both = [&](T x)
			{
				check(x);
				check(-x);
			};

			auto around = [&](T x)
			{
				both(x);
				both(std::nextafter(x, T(0)));
				both(std::nextafter(x, L::max()));
			};

			for (T v : {T(0), L::denorm_min(), L::min(), T(0x1p-27), T(0x1p-13), T(0.5), T(1), T(0x1p18), L::max()})
			{
				around(v);
			}

			for (int e = L::min_exponent - 1; e < L::max_exponent; ++e)
			{
				around(std::ldexp(T(1), e));
			}

			if constexpr (L::digits == 53)
			{
				// These midpoint neighbors need the third word of the reduced argument.
				for (T x : {T(0x1.6951f62a914c0p+16), T(0x1.f5d07c2e4fa85p+16), T(0x1.230c64615e37bp+17), T(0x1.2bd44cc19a1d7p+17)})
				{
					around(x);
				}
			}

			for (unsigned j = 1; j <= 512; ++j)
			{
				around(T(j) * T(0x1p-6));
			}

			// Directed rounding shifts the boundary by up to one unit, nearest by half a unit.
			constexpr T step = L::digits == 24 ? T(0x1p-12) : T(0x1p-25);

			for (unsigned j = 33; j < 512; j += 2)
			{
				const T x = T(j) * T(0x1p-6);
				around(x - step);
				around(x - step * T(0.5));
				around(x + step * T(0.5));
				around(x + step);
			}

			// Just beyond 2^18 * 64/pi, the cutoff for the fast reduction.
			constexpr unsigned end = 5340355;
			auto cell			   = [&](unsigned k)
			{
				mpfr_mul_ui(grid.out, grid.in[0], k, MPFR_RNDN);
				around(mpfr_get_scalar<T>(grid.out, MPFR_RNDN));
			};

			// These multiples of pi/32 lie unusually close to representable values.
			for (unsigned k : {29U, 29327U, 204551U, 409102U, 1081409U, 2162818U, 2670177U})
			{
				cell(2 * k);
			}

			for (unsigned k = 1; k <= 256; ++k)
			{
				cell(k);
			}

			for (unsigned k = 257; k <= end - 256; k += stride)
			{
				cell(k);
			}

			for (unsigned k = end - 255; k <= end; ++k)
			{
				cell(k);
			}

			std::mt19937_64 gen(0x53494E43U);

			for (unsigned j = 0; j < trials; ++j)
			{
				UInt word = static_cast<UInt>(gen());
				T x;
				std::memcpy(&x, &word, sizeof(T));
				if (std::isfinite(x))
				{
					check(x);
				}

				const T t = std::ldexp(T(gen() >> (65 - L::digits)), 1 - L::digits);
				check(t - T(0.5));
				check((2 * t - 1) * T(0x1p18)); // Small reduction range.
				check((2 * t - 1) * T(8));
			}

			for (unsigned c = 0; c < 2; ++c)
			{
				std::printf("%s p=%d mode=%x trials=%zu nonzero_error=%zu max=%llu ULP\n",
							c ? "cos" : "sin",
							L::digits,
							mode,
							n,
							mismatch[c],
							static_cast<unsigned long long>(worst[c]));
			}
		}

		std::printf("sincos p=%d failures=%zu\n", L::digits, failures);
		return mpfr_set_emin(old_min) == 0 && std::fesetround(FE_TONEAREST) == 0 && !failures;
	}
} // namespace

int main()
{
	const bool okay = check_angles<float>(CCM_TEST_SINCOS_STRIDE, CCM_TEST_SINCOS_TRIALS);
	return check_angles<double>(CCM_TEST_SINCOS_STRIDE, CCM_TEST_SINCOS_TRIALS) && okay ? 0 : 1;
}

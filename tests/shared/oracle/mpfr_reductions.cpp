// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "ccmath/ext/batch.hpp"
#include "ccmath/ext/delta_angle.hpp"
#include "ccmath/ext/repeat.hpp"
#include "ccmath/math/basic/fmod.hpp"
#include "ccmath/math/basic/remainder.hpp"
#include "ccmath/math/basic/remquo.hpp"
#include "mpfr_scalar.hpp"
#include "x87_control.hpp"

#include <cerrno>
#include <cfenv>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <limits>
#include <random>

namespace
{
	using namespace ccm::test::oracle;

#ifdef CCM_TEST_X87
	template <class T>
	constexpr int precision_passes = std::numeric_limits<T>::digits == 64 ? 3 : 1;
#else
	template <class T>
	constexpr int precision_passes = 1;
#endif

	template <typename T>
	bool same(T actual, T expected)
	{
		return actual == expected && std::signbit(actual) == std::signbit(expected);
	}

	template <typename T>
	bool verify(T x, T y, mpfr_scratch<2> & api)
	{
		mpfr_set_scalar(api.in[0], x);
		mpfr_set_scalar(api.in[1], y);
		long quotient = 0;
		if (mpfr_remquo(api.out, &quotient, api.in[0], api.in[1], MPFR_RNDN) != 0)
		{
			return false;
		}

		const T nearest = mpfr_get_scalar<T>(api.out, MPFR_RNDN);
		if (mpfr_fmod(api.out, api.in[0], api.in[1], MPFR_RNDN) != 0)
		{
			return false;
		}

		const T truncated = mpfr_get_scalar<T>(api.out, MPFR_RNDN);

		for (int mode : {FE_TONEAREST, FE_UPWARD, FE_DOWNWARD, FE_TOWARDZERO})
		{
			if (std::fesetround(mode) != 0)
			{
				return false;
			}
#ifdef CCM_TEST_X87
			// FPREM and FPREM1 ignore x87 precision control. Construct the reference at full precision.
			const auto cw = control_word();
#endif
			for (int pass = 0; pass < precision_passes<T>; ++pass)
			{
#ifdef CCM_TEST_X87
				const unsigned short selected = static_cast<unsigned short>((cw & ~0x300U) | (pass == 0 ? 0x300U : pass == 1 ? 0x200U : 0));
				if constexpr (precision_passes<T> > 1)
				{
					set_control(selected);
				}
#endif
				volatile T a = x;
				volatile T b = y;
				int q		 = 42;
				std::feclearexcept(FE_ALL_EXCEPT);
				errno			= 0;
				const T f		= ccm::fmod(a, b);
				const T r		= ccm::remainder(a, b);
				const T u		= ccm::remquo(a, b, &q);
				const int flags = std::fetestexcept(FE_INVALID | FE_INEXACT | FE_UNDERFLOW | FE_OVERFLOW | FE_DIVBYZERO);
#ifdef CCM_TEST_X87
				if constexpr (precision_passes<T> > 1)
				{
					const bool preserved = selected == control_word();
					set_control(cw);
					if (!preserved)
					{
						return false;
					}
				}
#endif
				if (!same(f, truncated) || !same(r, nearest) || !same(u, nearest) || q % 8 != quotient % 8 || flags != 0 || errno != 0)
				{
					std::fprintf(stderr,
								 "p=%d mode=%d x=%La y=%La fmod=%La vs %La remainder=%La remquo=%La vs %La q=%d vs %ld flags=%d errno=%d\n",
								 std::numeric_limits<T>::digits,
								 mode,
								 static_cast<long double>(x),
								 static_cast<long double>(y),
								 static_cast<long double>(f),
								 static_cast<long double>(truncated),
								 static_cast<long double>(r),
								 static_cast<long double>(u),
								 static_cast<long double>(nearest),
								 q,
								 quotient,
								 flags,
								 errno);
					return false;
				}
			}
		}

		return std::fesetround(FE_TONEAREST) == 0;
	}

	template <typename T>
	bool wrapping()
	{
		using L			   = std::numeric_limits<T>;
		constexpr T pi	   = ccm::numbers::pi_v<T>;
		constexpr T period = 2 * pi;
		constexpr T tiny   = L::denorm_min();
		constexpr T examples[]{T(0), -T(0), tiny, -tiny, L::min(), T(0.5), T(1), T(2), pi, -pi, period, -period, 2 * period, -2 * period, L::max(), -L::max()};
		mpfr_scratch<4> api;
		api.ensure(L::digits);
		mpfr_set_scalar(api.in[2], period);
		std::mt19937_64 rng(681203);
		std::uniform_int_distribution<int> distribution(L::min_exponent - L::digits, L::max_exponent - 2);
		const auto draw = [&rng, &distribution]()
		{
			const T m	  = 1 + std::generate_canonical<T, L::digits>(rng);
			const T value = std::scalbn(m, distribution(rng));
			return (rng() & 1) != 0 ? value : -value;
		};

		std::size_t total = 0;

		for (unsigned sample = 0; sample < 16384; ++sample)
		{
			const T x = sample < 256 ? examples[sample % 16] : draw();
			T y		  = sample < 256 ? examples[sample / 16] : draw();
			if (y == 0)
			{
				y = 1;
			}

			mpfr_set_scalar(api.in[0], x);
			mpfr_set_scalar(api.in[1], y);
			if (mpfr_remainder(api.out, api.in[0], api.in[2], MPFR_RNDN) != 0)
			{
				return false;
			}

			// GCC can load pi through FLDPI, which respects x87 rounding even for a constexpr value.
			const T rem = mpfr_get_scalar<T>(api.out, MPFR_RNDN);
			if (mpfr_mul_2ui(api.out, api.out, 1, MPFR_RNDN) != 0)
			{
				return false;
			}

			const bool negative_tie = mpfr_sgn(api.out) < 0 && mpfr_cmpabs(api.out, api.in[2]) == 0;
			if (mpfr_fmod(api.in[3], api.in[0], api.in[1], MPFR_RNDN) != 0)
			{
				return false;
			}

			for (int mode : {FE_TONEAREST, FE_UPWARD, FE_DOWNWARD, FE_TOWARDZERO})
			{
				if (std::fesetround(mode))
				{
					return false;
				}

				const auto rnd		   = mode == FE_UPWARD ? MPFR_RNDU : mode == FE_DOWNWARD ? MPFR_RNDD : mode == FE_TOWARDZERO ? MPFR_RNDZ : MPFR_RNDN;
				const T zero		   = mode == FE_DOWNWARD ? -T(0) : T(0);
				const T expected_angle = rem == 0 ? zero : negative_tie ? -rem : rem;
				T expected			   = zero;
				if (!mpfr_zero_p(api.in[3]))
				{
					if (mpfr_signbit(api.in[3]) != mpfr_signbit(api.in[1]))
					{
						mpfr_add(api.out, api.in[3], api.in[1], rnd);
						expected = mpfr_get_scalar<T>(api.out, rnd);
					}
					else
					{
						expected = mpfr_get_scalar<T>(api.in[3], rnd);
					}
				}

				volatile T a = x, b = y;
				const T angle	 = ccm::ext::delta_angle(T(0), a);
				const T repeated = ccm::ext::repeat(a, b);
				const T unsafe	 = ccm::ext::unsafe::repeat(a, b);
				if (!same(angle, expected_angle) || !same(repeated, expected) || !same(unsafe, expected))
				{
					std::fprintf(stderr,
								 "wrap p=%d mode=%d x=%La y=%La angle=%La vs %La repeat=%La unsafe=%La vs %La\n",
								 L::digits,
								 mode,
								 static_cast<long double>(x),
								 static_cast<long double>(y),
								 static_cast<long double>(angle),
								 static_cast<long double>(expected_angle),
								 static_cast<long double>(repeated),
								 static_cast<long double>(unsafe),
								 static_cast<long double>(expected));
					return false;
				}

				total += 3;
			}

			if (std::fesetround(FE_TONEAREST))
			{
				return false;
			}
		}

		std::printf("%zu wrapping evaluations at precision %d, including all four modes\n", total, L::digits);
		return true;
	}

	template <typename T>
	bool packed()
	{
		constexpr std::size_t length = 259;
		using L						 = std::numeric_limits<T>;
		constexpr int bound			 = L::digits == 24 ? 11 : 14;
		std::mt19937_64 rng(0x301f0aU);
		mpfr_scratch<2> api;
		api.ensure(L::digits);
		T xs[length + 1]{}, ys[length + 1]{}, values[length + 1]{}, r[length]{}, f[length]{};
		int q[length + 1]{}, low[length]{};
		auto * x		  = xs + 1;
		auto * y		  = ys + 1;
		auto * out		  = values + 1;
		auto * quot		  = q + 1;
		const auto sample = [&]()
		{
			const T m	= 1 + std::generate_canonical<T, L::digits>(rng);
			const int e = static_cast<int>(rng() % (2 * bound)) - bound;
			return std::scalbn(m, e);
		};

		std::size_t total = 0;

		for (int batch = 0; batch < (L::digits <= 53 ? 352 : 192); ++batch)
		{
			for (std::size_t j = 0; j < length; ++j)
			{
				x[j] = sample();
				y[j] = sample();
				if (batch % 4 == 1)
				{
					// Division can round onto an integer or half-integer from the wrong side.
					const T boundary = T((rng() % 1023) + 1) / 2;
					y[j]			 = 1 + std::generate_canonical<T, L::digits>(rng);
					x[j]			 = std::nextafter(y[j] * boundary, (rng() & 1) ? T(0) : L::infinity());
				}

				if (batch % 4 == 2)
				{
					x[j] = T(1 + rng() % 1999);
					y[j] = T(2);
				}

				if (batch % 4 == 3 && j % 29 == 0)
				{
					x[j] = j % 2 == 0 ? T(0) : L::max();
					y[j] = L::denorm_min();
				}

				if (batch >= 128 && batch < 192)
				{
					constexpr int ymin = L::digits == 24 ? -32 : -256;
					constexpr int ymax = L::digits == 24 ? 80 : 512;
					constexpr int dmin = L::digits == 24 ? -90 : -700;
					constexpr int dmax = L::digits == 24 ? 23 : 30;
					const int edge	   = (batch / 4) % 4;
					const T m		   = 1 + std::generate_canonical<T, L::digits>(rng);
					y[j]			   = std::scalbn(m, edge == 0 ? ymin : edge == 1 ? ymax - 1 : 0);
					x[j]			   = std::scalbn(y[j], (batch & 1) != 0 ? dmax : dmin);
					x[j]			   = std::nextafter(x[j], (batch & 1) != 0 ? T(0) : L::infinity());
					if (edge == 2)
					{
						x[j] = std::nextafter(y[j] * (std::scalbn(T(1), dmax) - T(0.5)), (j & 1U) != 0 ? T(0) : L::infinity());
					}

					if (edge == 3 && j % 19 == 0)
					{
						y[j] = std::scalbn(T(1), ymax);
					}
				}

				if (batch >= 192)
				{
					constexpr int split		= L::digits == 24 ? 12 : 26;
					constexpr int cutoff	= L::digits == 24 ? 12 : 25;
					constexpr int limit		= L::digits == 24 ? 23 : 30;
					constexpr int ymin		= L::digits == 24 ? -32 : -256;
					constexpr int ymax		= L::digits == 24 ? 79 : 511;
					const auto k			= (batch - 192) % 10;
					const std::size_t index = static_cast<std::size_t>((batch - 192) / 10) * (length - 3) + j;
					const auto low_mask		= (1U << split) - 1;
					const T lo				= T(k % 2 ? low_mask : static_cast<unsigned>(index) & low_mask) * L::epsilon();
					const T hi				= k < 3 || k == 8 ? T(2) - std::scalbn(L::epsilon(), split) : T(1);
					y[j]					= std::scalbn(hi + lo, (j & 1U) ? ymin : ymax);
					const T edge			= std::scalbn(T(1), k == 8 ? limit : cutoff);
					const T pivot			= edge * y[j];
					if (k <= 1 || k == 8 || (k == 9 && (j & 3U) != 1))
					{
						x[j] = std::nextafter(pivot, T(0));
					}
					else if (k <= 3 || k == 9)
					{
						x[j] = pivot;
					}
					else if (k <= 5)
					{
						x[j] = std::nextafter(pivot, L::infinity());
					}
					else
					{
						x[j] = (edge - (k == 6 ? T(0.5) : T(1.5))) * y[j];
					}
				}

				if ((rng() & 1) != 0)
				{
					x[j] = -x[j];
				}

				if ((rng() & 1) != 0)
				{
					y[j] = -y[j];
				}

				mpfr_set_scalar(api.in[0], x[j]);
				mpfr_set_scalar(api.in[1], y[j]);
				long quotient = 0;
				if (mpfr_remquo(api.out, &quotient, api.in[0], api.in[1], MPFR_RNDN) != 0)
				{
					return false;
				}

				low[j] = static_cast<int>(quotient % 8);
				r[j]   = mpfr_get_scalar<T>(api.out, MPFR_RNDN);
				if (mpfr_fmod(api.out, api.in[0], api.in[1], MPFR_RNDN) != 0)
				{
					return false;
				}

				f[j] = mpfr_get_scalar<T>(api.out, MPFR_RNDN);
			}

			for (int mode : {FE_TONEAREST, FE_DOWNWARD, FE_UPWARD, FE_TOWARDZERO})
			{
				if (std::fesetround(mode) != 0)
				{
					return false;
				}

				for (int op = 0; op < 3; ++op)
				{
					for (std::size_t j = 0; j < length; ++j)
					{
						out[j]	= x[j];
						quot[j] = 42;
					}

					if (std::feclearexcept(FE_ALL_EXCEPT) != 0)
					{
						return false;
					}

					const int preset = batch % 3 == 0 ? FE_DIVBYZERO : batch % 3 == 1 ? FE_INEXACT : 0;
					if (preset != 0 && std::feraiseexcept(preset) != 0)
					{
						return false;
					}

					const int before = std::fetestexcept(FE_ALL_EXCEPT);
					errno			 = EILSEQ;
					if (op == 0)
					{
						ccm::ext::batch::fmod(out, y, out, length);
					}

					if (op == 1)
					{
						ccm::ext::batch::remainder(out, y, out, length);
					}

					if (op == 2)
					{
						ccm::ext::batch::remquo(out, y, out, quot, length);
					}

					const int error = errno;
					const int after = std::fetestexcept(FE_ALL_EXCEPT);
					if (before != after || error != EILSEQ || std::fegetround() != mode)
					{
						std::fprintf(stderr, "packed p=%d batch=%d op=%d mode=%d flags=%d/%d errno=%d\n", L::digits, batch, op, mode, before, after, error);
						return false;
					}

					for (std::size_t j = 0; j < length; ++j)
					{
						const T expected = (op == 0 ? f : r)[j];
						if (!same(out[j], expected) || (op == 2 && quot[j] != low[j]))
						{
							std::fprintf(stderr,
										 "packed p=%d batch=%d op=%d mode=%d x=%La y=%La got=%La expected=%La q=%d vs %d\n",
										 L::digits,
										 batch,
										 op,
										 mode,
										 static_cast<long double>(x[j]),
										 static_cast<long double>(y[j]),
										 static_cast<long double>(out[j]),
										 static_cast<long double>(expected),
										 quot[j],
										 low[j]);
							return false;
						}
					}

					total += length;
				}
			}

			if (std::fesetround(FE_TONEAREST) != 0)
			{
				return false;
			}
		}

		std::printf("%zu exact batch evaluations at precision %d, including all four modes\n", total, L::digits);
		return true;
	}

	template <typename T>
	bool run()
	{
		using L = std::numeric_limits<T>;
		mpfr_scratch<2> api;
		api.ensure(L::digits);
		constexpr T tiny	 = L::denorm_min();
		constexpr T small	 = L::min();
		constexpr T high	 = L::max();
		constexpr T boundary = small / L::epsilon();
		const T values[]{tiny,
						 2 * tiny,
						 3 * tiny,
						 small - tiny,
						 small,
						 small + tiny,
						 boundary - small,
						 boundary,
						 T{0.5},
						 T{1} - L::epsilon() / 2,
						 T{1},
						 T{1} + L::epsilon(),
						 T{1.5},
						 T{2},
						 T{3},
						 T{7.5},
						 T{8.5},
						 high};
		std::size_t count = 0;

		for (T y : values)
		{
			for (T x : values)
			{
				if (!verify(x, y, api) || !verify(-x, y, api) || !verify(x, -y, api) || !verify(-x, -y, api))
				{
					return false;
				}

				count += 4;
			}

			if (!verify(T{0}, y, api) || !verify(-T{0}, y, api))
			{
				return false;
			}

			count += 2;
		}

		std::mt19937_64 rng(0x529C17U);
		std::uniform_int_distribution<int> exponent(L::min_exponent - L::digits, L::max_exponent - 2);
		const auto sample = [&rng](int e)
		{
			const T significand = 1 + std::generate_canonical<T, L::digits>(rng);
			return std::scalbn((rng() & 1U) != 0 ? significand : -significand, e);
		};

		for (int i = 0; i < 4096; ++i)
		{
			const int gap = i % 16;
			const int e	  = i % 3 == 0 ? exponent(rng) : -gap;
			const T x	  = sample(e);
			const T y	  = sample(i % 3 == 0 ? exponent(rng) : e + gap - 12);
			if (!verify(x, y, api) || !verify(static_cast<T>(2 * i + 1), T{2}, api))
			{
				return false;
			}

			count += 2;
		}

		// With x = 2^gap the truncated divisor can overestimate the quotient by one.
		for (int gap = 0; gap <= 64; ++gap)
		{
			const T q = std::scalbn(T(1), gap);

			// A rounded-up estimate can reach 2^(gap+1) for finite x.
			for (int offset = 0; offset <= 2; ++offset)
			{
				const T y = std::scalbn(T(1), L::max_exponent - 1 - gap - offset);
				const T x = std::scalbn(high, -offset);

				for (T b : {y, std::nextafter(y, high)})
				{
					if (!verify(x, b, api) || !verify(-x, b, api))
					{
						return false;
					}

					count += 2;
				}
			}

			for (T x : {q, std::nextafter(q, T(0)), std::nextafter(q, L::infinity())})
			{
				for (T y : {T(1), T(1) + L::epsilon(), T(1.5), T(2) - L::epsilon()})
				{
					if (!verify(x, y, api) || !verify(x, -y, api) || !verify(-x, y, api) || !verify(-x, -y, api))
					{
						return false;
					}

					count += 4;
				}
			}

			if (gap <= L::digits - 2)
			{
				if (!verify(q + T(0.5), T(1), api) || !verify(-q - T(1.5), T(1), api))
				{
					return false;
				}

				count += 2;
			}

			for (int j = 0; j < 24; ++j)
			{
				const T x = sample(gap), y = sample(0);
				if (!verify(x, y, api))
				{
					return false;
				}

				++count;
			}
		}

		if constexpr (L::digits == 24 && sizeof(T) == 4)
		{
			constexpr std::uint32_t step = 1U << 21;

			for (std::uint32_t e = 0; e < 255; ++e)
			{
				for (std::uint32_t offset : {1U, 3 * step - 1, 3 * step, 4 * step - 1})
				{
					for (std::uint32_t gap : {0U, 1U, step - 1, step, step + 1})
					{
						const std::uint32_t b = (e << 23) + offset, a = b + gap;
						if (a >= 0x7f800000U)
						{
							continue;
						}

						T x, y;
						std::memcpy(&x, &a, sizeof(T));
						std::memcpy(&y, &b, sizeof(T));
						if (!verify(x, y, api) || !verify(-x, y, api) || !verify(x, -y, api) || !verify(-x, -y, api))
						{
							return false;
						}

						count += 4;
					}
				}
			}
		}

		if constexpr (L::digits == 64)
		{
			// The x87 divisor cutoff is biased exponent 65. FPREM switches to partial reduction at a gap of 64.
			for (int e : {L::min_exponent + 62, L::min_exponent + 63, L::min_exponent + 64, 0, L::max_exponent - 66})
			{
				for (int gap : {-2, -1, 0, 1, 60, 61, 62, 63, 64, 65})
				{
					for (T a : {T(1), T(1) + L::epsilon(), T(1.5), T(2) - L::epsilon()})
					{
						for (T b : {T(1), T(1) + L::epsilon(), T(1.5), T(2) - L::epsilon()})
						{
							const T x = std::scalbn(a, e + gap), y = std::scalbn(b, e);
							if (!verify(x, y, api) || !verify(-x, y, api) || !verify(x, -y, api) || !verify(-x, -y, api))
							{
								return false;
							}

							count += 4;
						}
					}
				}
			}
		}

		constexpr int lowest = L::min_exponent - L::digits;
		constexpr int span	 = L::max_exponent - 1 - lowest;

		for (int distance = 0; distance <= span; ++distance)
		{
			if constexpr (L::digits == 64)
			{
				const int e = distance < L::max_exponent ? 0 : L::max_exponent - 1 - distance;
				if (!verify(sample(e + distance), sample(e), api))
				{
					return false;
				}

				++count;
			}

			if constexpr (L::digits > 53)
			{
				if (distance > 80 && distance % 64 > 2 && distance % 64 < 62 && distance + 2 < span)
				{
					continue;
				}
			}

			for (const T divisor : {T(1), T(1) + L::epsilon(), T(1.5), T(2) - L::epsilon()})
			{
				const int scale = distance < L::max_exponent ? 0 : L::max_exponent - 1 - distance;
				const T y		= std::scalbn(divisor, scale);
				const T x		= std::scalbn(T(2) - L::epsilon(), scale + distance);
				if (!verify(x, y, api) || !verify(-x, -y, api))
				{
					return false;
				}

				count += 2;
			}
		}

		std::printf("%zu exact remainder evaluations at precision %d, including all four modes\n", count * 12 * precision_passes<T>, L::digits);
		return true;
	}
} // namespace

int main()
{
	return wrapping<float>() && wrapping<double>() && wrapping<long double>() && run<float>() && run<double>() && run<long double>() && packed<float>() &&
				   packed<double>() && packed<long double>()
			   ? 0
			   : 1;
}

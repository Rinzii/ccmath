// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "mpfr_scalar.hpp"

#include <ccmath/__internal/support/fenv/fenv_support.hpp>

#include <array>
#include <cerrno>
#include <cfenv>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <random>
#include <type_traits>

#if (defined(_M_X64) && !defined(_M_ARM64EC)) || defined(__x86_64__)
	#include <immintrin.h>
	#define CCM_TEST_REDUCTION_MXCSR 1
#endif

namespace independent
{
	template <class T>
	void packed_remainders(int, T *, const T *, const T *, int *, std::size_t);
}

namespace
{
	using namespace ccm::test::oracle;
	namespace fenv			  = ccm::_internal::support::fenv;
	constexpr bool exceptions = (fenv::ccm_math_err_handling() & fenv::get_mode(fenv::ccm_math_err_mode::eErrnoExcept)) != 0;
	constexpr bool errors	  = (fenv::ccm_math_err_handling() & fenv::get_mode(fenv::ccm_math_err_mode::eErrno)) != 0;
	constexpr int flags		  = FE_DIVBYZERO | FE_OVERFLOW | FE_UNDERFLOW | FE_INEXACT | FE_INVALID;

	template <class To, class From>
	To bits(From word)
	{
		static_assert(sizeof(From) == sizeof(To));
		To v{};
		std::memcpy(&v, &word, sizeof(v));
		return v;
	}

	template <class T>
	bool run()
	{
		using L			  = std::numeric_limits<T>;
		using U			  = std::conditional_t<sizeof(T) == 4, std::uint32_t, std::uint64_t>;
		constexpr U sign  = U(1) << (sizeof(U) * 8 - 1);
		constexpr U unit  = U(1) << (L::digits - 1);
		constexpr U inf	  = sign - unit;
		constexpr U quiet = unit / 2;
		constexpr U one	  = inf / 2 - quiet;
		constexpr U two	  = one + unit;
#ifdef CCM_CONFIG_DETERMINISTIC
		constexpr U invalid_result = inf | quiet;
#else
		constexpr U invalid_result = sign | inf | quiet;
#endif
		constexpr std::size_t capacity = 521;
		std::array<U, capacity> a{}, b{}, f{}, r{};
		std::array<int, capacity> q{};
		alignas(32) std::array<T, capacity + 18> left{}, right{}, dst{};
		alignas(32) std::array<int, capacity + 18> quot{};
		mpfr_scratch<2> api;
		api.ensure(L::digits);
		std::mt19937_64 random(15977);
		std::size_t total = 0;
		unsigned flush	  = 0;
#ifdef CCM_TEST_REDUCTION_MXCSR
		alignas(16) unsigned char state[512]{};
		_fxsave(state);
		if (state[28] & 0x40)
		{
			flush = 0x8040u;
		}
#endif
		if (std::fesetround(FE_TONEAREST))
		{
			return false;
		}

		const auto check = [&](std::size_t count, unsigned round, [[maybe_unused]] unsigned control = 0)
		{
			bool domain = false, invalid = false;

			for (std::size_t j = 0; j < count; ++j)
			{
				const U x = a[j] & ~sign, y = b[j] & ~sign;
				q[j] = 0;
				if (x > inf || y > inf)
				{
					invalid |= (x > inf && !(x & quiet)) || (y > inf && !(y & quiet));
					f[j] = r[j] = (x > inf ? a[j] : b[j]) | quiet;
				}
				else if (x == inf || y == 0)
				{
					domain = invalid = true;
					f[j] = r[j] = invalid_result;
				}
				else if (x == 0 || y == inf)
				{
					f[j] = r[j] = a[j];
				}
				else
				{
					mpfr_set_scalar(api.in[0], bits<T>(a[j]));
					mpfr_set_scalar(api.in[1], bits<T>(b[j]));
					long quotient = 0;
					if (mpfr_remquo(api.out, &quotient, api.in[0], api.in[1], MPFR_RNDN) != 0)
					{
						return false;
					}

					q[j] = static_cast<int>(quotient % 8);
					r[j] = bits<U>(mpfr_get_scalar<T>(api.out, MPFR_RNDN));
					if (mpfr_fmod(api.out, api.in[0], api.in[1], MPFR_RNDN) != 0)
					{
						return false;
					}

					f[j] = bits<U>(mpfr_get_scalar<T>(api.out, MPFR_RNDN));
				}
			}

			const auto nbytes = sizeof(T) * count;
			const auto offset = 1 + round % 8;
			auto * x		  = left.data() + offset;
			auto * y		  = right.data() + 9 - offset;
			auto * qp		  = quot.data() + offset;

			for (int mode : {FE_TONEAREST, FE_UPWARD, FE_DOWNWARD, FE_TOWARDZERO})
			{
				if (std::fesetround(mode))
				{
					return false;
				}

				for (int op = 0; op < 3; ++op)
				{
					for (int alias = 0; alias < 3; ++alias)
					{
						std::memcpy(x, a.data(), nbytes);
						std::memcpy(y, b.data(), nbytes);
						T * out = alias == 1 ? x : alias == 2 ? y : dst.data() + 1;
						out[-1] = out[count] = T(-37);
						qp[-1] = qp[count] = 43;

						for (std::size_t j = 0; j < count; ++j)
						{
							qp[j] = 43;
						}

						if (std::feclearexcept(FE_ALL_EXCEPT))
						{
							return false;
						}

						const int preset = round % 3 == 0 ? FE_INEXACT : round % 3 == 1 ? FE_DIVBYZERO : 0;
						if (preset && std::feraiseexcept(preset))
						{
							return false;
						}

						const int before = std::fetestexcept(flags);
						errno			 = EILSEQ;
#ifdef CCM_TEST_REDUCTION_MXCSR
						const auto saved = _mm_getcsr();
						if (control)
						{
							_mm_setcsr(saved | control);
						}
#endif
						independent::packed_remainders(op, out, x, y, qp, count);
						const int error	 = errno;
						const int raised = std::fetestexcept(flags);
#ifdef CCM_TEST_REDUCTION_MXCSR
						const auto changed = (_mm_getcsr() ^ (saved | control)) & ~static_cast<unsigned>(_MM_EXCEPT_MASK);
						if (control)
						{
							_mm_setcsr(saved);
						}

						if (changed)
						{
							return false;
						}
#endif
						const int want = before | ((exceptions && invalid) ? FE_INVALID : 0);
						if (raised != want || error != (domain && errors ? EDOM : EILSEQ) || std::fegetround() != mode || out[-1] != T(-37) ||
							out[count] != T(-37) || qp[-1] != 43 || qp[count] != 43 || (out != x && std::memcmp(x, a.data(), nbytes)) ||
							(out != y && std::memcmp(y, b.data(), nbytes)))
						{
							std::fprintf(stderr,
										 "batch p%d case%u op%d mode%d alias%d count%zu flags%x/%x errno%d domain%d\n",
										 L::digits,
										 round,
										 op,
										 mode,
										 alias,
										 count,
										 raised,
										 want,
										 error,
										 int(domain));
							return false;
						}

						for (std::size_t j = 0; j < count; ++j)
						{
							const auto z = bits<U>(out[j]);
							if (z != (op == 0 ? f[j] : r[j]) || qp[j] != (op == 2 ? q[j] : 43))
							{
								std::fprintf(stderr,
											 "batch p%d case%u op%d mode%d alias%d n%zu lane%zu a%llx b%llx got%llx expected%llx q%d/%d\n",
											 L::digits,
											 round,
											 op,
											 mode,
											 alias,
											 count,
											 j,
											 static_cast<unsigned long long>(a[j]),
											 static_cast<unsigned long long>(b[j]),
											 static_cast<unsigned long long>(z),
											 static_cast<unsigned long long>(op == 0 ? f[j] : r[j]),
											 qp[j],
											 q[j]);
								return false;
							}
						}

						total += count;
					}
				}
			}

			return std::fesetround(FE_TONEAREST) == 0;
		};

		// With DAZ, a floating-point comparison can treat a subnormal divisor as zero.
		for (unsigned j = 0; j < 33; ++j)
		{
			a[j] = (one + j) | (j & 1 ? sign : 0);
			b[j] = (U(1) << (j % (L::digits - 1))) | (j & 2 ? sign : 0);
		}

		for (unsigned count : {1u, 2u, 3u, 4u, 7u, 8u, 9u, 16u, 17u, 33u})
		{
			if (!check(count, 3000 + count) || !check(count, 3000 + count, flush))
			{
				return false;
			}
		}

		// The first payload wins even when only the second NaN signals.
		constexpr U values[]{0,
							 sign,
							 1,
							 sign | 1,
							 unit - 1,
							 unit,
							 unit + 1,
							 one - 1,
							 one,
							 one + 1,
							 sign | two,
							 inf - 1,
							 inf,
							 sign | inf,
							 inf | 3,
							 sign | inf | 5,
							 inf | quiet | 9,
							 sign | inf | quiet | 17};
		constexpr std::size_t n = sizeof(values) / sizeof(*values);
		static_assert(n * n <= capacity);

		for (std::size_t j = 0; j < n * n; ++j)
		{
			a[j] = values[j / n];
			b[j] = values[j % n];
		}

		if (!check(n * n, 0) || !check(n * n, 1, flush))
		{
			return false;
		}

		constexpr U pairs[][2] = {{one, two},
								  {one + 1, two},
								  {one - 1, two},
								  {sign, two},
								  {inf, one},
								  {one, 0},
								  {sign | inf | 5, sign | inf | quiet | 23},
								  {inf | quiet | 13, inf | 7},
								  {one, sign | inf | 3},
								  {inf | quiet | 9, 0},
								  {inf, inf},
								  {one, inf},
								  {sign | 1, unit},
								  {unit + 1, 1},
								  {inf - 1, unit - 1},
								  {sign | one, sign | two}};

		for (unsigned count = 0; count <= 33; ++count)
		{
			a.fill(sign | (one - 1));
			b.fill(two);
			if (!check(count, count))
			{
				return false;
			}

			for (unsigned j = 0; j < count; ++j)
			{
				const auto & pair = pairs[(j + 3 * count) % 16];
				a[j]			  = pair[0];
				b[j]			  = pair[1];
				if (!check(count, 37 * count + j))
				{
					return false;
				}

				a[j] = sign | (one - 1);
				b[j] = two;
			}
		}

		// Packed division must preserve errors raised in the zero-quotient prefix.
		for (unsigned k = 0; k < 32; ++k)
		{
			a.fill(one + unit + quiet);
			b.fill(one);

			for (unsigned j = 0; j < 16 + k; ++j)
			{
				a[j] = one - unit - 1;
			}

			a[16 + k] = (k & 1) ? (inf | 3) : inf;
			if (!check(96, 2000 + k))
			{
				return false;
			}
		}

		constexpr int highest = L::max_exponent - L::min_exponent;

		for (int gap = 0; gap <= highest; ++gap)
		{
			const U ex = U(gap + 1) * unit;

			for (unsigned j = 0; j < 19; ++j)
			{
				const U ma = (j % 3 == 0) ? unit - 1 : (j % 3 == 1) ? U(0) : (U(random()) & (unit - 1));
				const U mb = (j % 4 == 0) ? unit - 1 : (j % 4 == 1) ? U(0) : (j % 4 == 2) ? U(1) : (U(random()) & (unit - 1));
				a[j]	   = ex | ma | (U(random()) & sign);
				b[j]	   = unit | mb | (U(random()) & sign);
			}

			if (!check(19, 3000 + static_cast<unsigned>(gap), gap % 2 ? flush : 0))
			{
				return false;
			}
		}

		// Eight lanes cover every mask for the narrower vectors too.
		for (unsigned mask = 0; mask < 256; ++mask)
		{
			for (unsigned j = 0; j < 128; ++j)
			{
				if (mask & (1u << (j % 8)))
				{
					const auto & pair = pairs[(j / 8 + j % 8) % 16];
					a[j]			  = pair[0];
					b[j]			  = pair[1];
				}
				else
				{
					a[j] = bits<U>(T(1 + 2 * (random() % 4098))) | (U(random()) & sign);
					b[j] = two | (U(random()) & sign);
				}
			}

			if (!check(128, mask) || !check(128, mask, flush))
			{
				return false;
			}
		}

		// Adjacent normal inputs can still have a subnormal difference.
		for (unsigned e = 2; e <= L::digits + 1; ++e)
		{
			for (unsigned j = 0; j < 97; ++j)
			{
				const U den = e * unit + U((j / 4) % 3);
				const U num = den - U(1 + (j / 12) % 3);
				a[j]		= num | ((j & 1) ? sign : 0);
				b[j]		= den | ((j & 2) ? sign : 0);
			}

			if (!check(97, 1000 + e) || !check(97, 1000 + e, flush))
			{
				return false;
			}
		}

		for (unsigned k = 0; k < 320; ++k)
		{
			for (unsigned j = 0; j < capacity; ++j)
			{
				auto x = U(random()), y = U(random());
				if (k < 64)
				{
					x = values[random() % n];
					y = values[random() % n];
				}
				else if (k < 128)
				{
					// The half-integer cases include a carry out of digit 4095.
					constexpr unsigned exp = L::digits == 24 ? 23 : 25;
					constexpr unsigned limits[]{0, 1, 4094, 4095, 4096, 4097, (1u << exp) - 2, (1u << exp) - 1};
					const T v = bits<T>(one | (y & (unit - 1)));
					const T z = (T(limits[(k + j) % 8]) + T(0.5)) * v;
					x		  = (bits<U>(z) + U(random() % 3) - 1) | (x & sign);
					y		  = bits<U>(v) | (y & sign);
				}
				else if (k < 192)
				{
					const U divisor = 2 * unit + U(k % 3) - 1;
					x				= ((divisor - unit) + U(j + 1 == capacity ? 1 : 0)) | (x & sign);
					y				= divisor | (y & sign);
				}
				else if (k < 256)
				{
					x &= sign | (2 * unit - 1);
					y &= sign | (2 * unit - 1);
				}

				a[j] = x;
				b[j] = y;
			}

			if (!check(capacity - k % 8, k, k % 2 ? flush : 0))
			{
				return false;
			}
		}

		std::printf("packed reductions p%d evaluations=%zu wrong=0\n", L::digits, total);
		return true;
	}
} // namespace

int main()
{
	const bool f = run<float>(), d = run<double>();
	return f && d ? 0 : 1;
}

// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include <mpfr.h>

#include <ccmath/__internal/predef/optimization.hpp>

#include <array>
#include <cerrno>
#include <cfenv>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <random>
#include <type_traits>

namespace independent
{
	template <class T>
	void roots(T *, const T *, std::size_t);
	template <class T>
	void residues(T *, const T *, const T *, std::size_t);
	template <class T>
	void discard_root(const T *);
	template <class T>
	void discard_residue(const T *);
} // namespace independent

namespace native
{
	template <class T>
	void roots(T *, const T *, std::size_t);
	template <class T>
	void residues(T *, const T *, const T *, std::size_t);
} // namespace native

namespace
{
	template <class T>
	using Word = std::conditional_t<sizeof(T) == 4, std::uint32_t, std::uint64_t>;

	template <class To, class From>
	To bits(From x)
	{
		static_assert(sizeof(To) == sizeof(From));
		To result;
		std::memcpy(&result, &x, sizeof(x));
		return result;
	}

	template <class T>
	bool match(T x, T y)
	{
		constexpr Word<T> max_finite = sizeof(T) == 4 ? 0x7f7fffffu : 0x7fefffffffffffffull;
		constexpr Word<T> mask		 = std::numeric_limits<Word<T>>::max() >> 1;
		const auto a = bits<Word<T>>(x), b = bits<Word<T>>(y);
		if ((b & mask) > max_finite + 1)
		{
			return (a & mask) > max_finite + 1 && (a & (Word<T>(1) << (std::numeric_limits<T>::digits - 2))) != 0;
		}

		return a == b;
	}

	template <class T>
	T get_value(mpfr_srcptr r, mpfr_rnd_t rounding)
	{
		if constexpr (std::is_same_v<T, float>)
		{
			return mpfr_get_flt(r, rounding);
		}
		else
		{
			return mpfr_get_d(r, rounding);
		}
	}

	template <class T>
	bool run()
	{
		using L			   = std::numeric_limits<T>;
		constexpr size_t n = 1024;
		std::array<T, n> x{}, y{}, ours{}, ref{}, standard{};
		std::mt19937_64 g(74291);
		mpfr_t a, b, r;
		mpfr_inits2(L::digits, a, b, r, (mpfr_ptr) nullptr);
#if defined(CCM_MATH_HAS_NO_ERRNO) || defined(__NO_MATH_ERRNO__)
		constexpr int domain_errno = 0;
#else
		constexpr int domain_errno = EDOM;
#endif
#if defined(CCM_MATH_HAS_NO_EXCEPT)
		constexpr int invalid_flag = 0;
#else
		constexpr int invalid_flag = 1;
#endif
		bool ok = true;

		for (int mode : {FE_TONEAREST, FE_UPWARD, FE_DOWNWARD, FE_TOWARDZERO})
		{
			if (std::fesetround(mode) != 0)
			{
				mpfr_clears(a, b, r, (mpfr_ptr) nullptr);
				return false;
			}

			const auto rnd = mode == FE_DOWNWARD ? MPFR_RNDD : mode == FE_UPWARD ? MPFR_RNDU : mode == FE_TOWARDZERO ? MPFR_RNDZ : MPFR_RNDN;

			for (int test = 0; test < 4; ++test)
			{
				using U = Word<T>;
				T input = T(-1);
				if (test >= 2)
				{
					const auto u = U(bits<U>(L::infinity()) | 1 | (test == 3 ? (U(1) << (L::digits - 2)) : 0));
					std::memcpy(&input, &u, sizeof(T));
				}

				std::feclearexcept(FE_ALL_EXCEPT);
				errno = 0;
				independent::discard_root<T>(test ? &input : nullptr);
				const int err	   = errno;
				const bool flagged = std::fetestexcept(FE_INVALID) != 0;
				if (err != (test < 2 ? domain_errno : 0) || flagged != (test != 3 && invalid_flag))
				{
					std::fprintf(stderr, "discard p%d mode%d case%d errno=%d invalid=%d\n", L::digits, mode, test, err, int(flagged));
					ok = false;
				}

				std::feclearexcept(FE_ALL_EXCEPT);
				errno = 0;
				independent::discard_residue<T>(test ? &input : nullptr);
				const int mod_errno = errno;
				const bool mod_flag = std::fetestexcept(FE_INVALID) != 0;
				if (mod_errno != (test == 0 ? domain_errno : 0) || mod_flag != ((test == 0 || test == 2) && invalid_flag))
				{
					std::fprintf(stderr, "discard fmod p%d mode%d case%d errno=%d invalid=%d\n", L::digits, mode, test, mod_errno, int(mod_flag));
					ok = false;
				}
			}

			for (bool root : {true, false})
			{
				const char * func = root ? "sqrt" : "fmod";
				x.fill(T(4));
				y.fill(T(2));
				constexpr std::size_t lengths[]{1, 2, 3, 4, 7, 8, 9, 15, 16, 17, 31, 32, 33, n - 1, n};

				for (std::size_t size : lengths)
				{
					// 4 mod 3 is exact even though 4 / 3 is not.
					for (std::size_t j = 0; j < size; ++j)
					{
						y[j] = T(3);
					}

					for (bool ccm : {true, false})
					{
						std::feclearexcept(FE_ALL_EXCEPT);
						errno = EILSEQ;
						if (root)
						{
							(ccm ? independent::roots<T> : native::roots<T>)(ours.data(), x.data(), size);
						}
						else
						{
							(ccm ? independent::residues<T> : native::residues<T>)(ours.data(), x.data(), y.data(), size);
						}

						const int error = errno;
						const int flags = std::fetestexcept(FE_ALL_EXCEPT);
						if (ccm && (flags != 0 || error != EILSEQ))
						{
							std::fprintf(stderr, "exact %s p%d mode%d n%zu flags=%x errno=%d\n", func, L::digits, mode, size, flags, error);
							ok = false;
						}

						if (!ccm && (flags != 0 || error != EILSEQ) && mode == FE_TONEAREST)
						{
							std::printf("native exact %s p%d n%zu flags=%x errno=%d\n", func, L::digits, size, flags, error);
						}

						if (ccm)
						{
							for (std::size_t j = 0; j < size; ++j)
							{
								if (ours[j] != (root ? T(2) : T(1)))
								{
									std::fprintf(stderr, "exact %s p%d n%zu lane%zu\n", func, L::digits, size, j);
									ok = false;
								}
							}
						}
					}

					y.fill(T(2));

					for (std::size_t bad : {size / 2, size - 1})
					{
						if (root)
						{
							x[bad] = -1;
						}
						else
						{
							y[bad] = 0;
						}

						for (bool ccm : {true, false})
						{
							std::feclearexcept(FE_ALL_EXCEPT);
							errno = 0;
							if (ccm)
							{
								if (root)
								{
									independent::roots(ours.data(), x.data(), size);
								}
								else
								{
									independent::residues(ours.data(), x.data(), y.data(), size);
								}
							}
							else
							{
								if (root)
								{
									native::roots(ours.data(), x.data(), size);
								}
								else
								{
									native::residues(ours.data(), x.data(), y.data(), size);
								}
							}

							const int error	  = errno;
							const int invalid = std::fetestexcept(FE_INVALID) != 0;
							if (mode == FE_TONEAREST && bad == size - 1)
							{
								std::printf("%s,%s,p%d,n%zu,errno=%d,invalid=%d\n", ccm ? "ccm" : "std", func, L::digits, size, error, invalid);
							}

							if (ccm && (error != domain_errno || invalid != invalid_flag || !match(ours[bad], L::quiet_NaN())))
							{
								std::fprintf(stderr,
											 "%s p%d mode%d n%zu errno=%d expected=%d invalid=%d expected=%d\n",
											 func,
											 L::digits,
											 mode,
											 size,
											 error,
											 domain_errno,
											 invalid,
											 invalid_flag);
								ok = false;
							}
						}

						x[bad] = 4;
						y[bad] = 2;
					}
				}

				for (int k = 0; k < 4; ++k)
				{
					constexpr auto quiet = Word<T>(1) << (L::digits - 2);
					const auto payload =
						Word<T>(bits<Word<T>>(L::infinity()) | 0x35U | ((k & 1) ? quiet : 0) | ((k & 2) ? (Word<T>(1) << (sizeof(T) * 8 - 1)) : 0));
					std::memcpy(&x[17], &payload, sizeof(T));
					std::feclearexcept(FE_ALL_EXCEPT);
					errno = EILSEQ;
					if (root)
					{
						independent::roots(ours.data(), x.data(), n);
					}
					else
					{
						independent::residues(ours.data(), x.data(), y.data(), n);
					}

					const int error = errno;
					const int flags = std::fetestexcept(FE_INVALID | FE_INEXACT | FE_DIVBYZERO | FE_OVERFLOW | FE_UNDERFLOW);
					const int want	= (k & 1) || !invalid_flag ? 0 : FE_INVALID;
					if (error != EILSEQ || flags != want || bits<Word<T>>(ours[17]) != (payload | quiet))
					{
						std::fprintf(stderr, "%s p%d mode%d NaN %d errno=%d flags=%d expected=%d\n", func, L::digits, mode, k, error, flags, want);
						ok = false;
					}

					x[17] = 4;
				}

				std::size_t own_diff = 0, std_diff = 0, total = 0, sign_errors = 0, nan_errors = 0;
				T samples[]{T(0),
							-T(0),
							L::denorm_min(),
							-L::denorm_min(),
							L::min(),
							L::max(),
							T(1),
							T(-1),
							L::infinity(),
							-L::infinity(),
							L::quiet_NaN(),
							L::signaling_NaN(),
							T(0.5),
							T(2),
							T(1) - L::epsilon() / 2,
							T(1) + L::epsilon()};

				// Avoid conversion of a signaling constant to an already quiet NaN.
				const Word<T> signaling = bits<Word<T>>(L::infinity()) | Word<T>{0x35};
				std::memcpy(&samples[11], &signaling, sizeof(signaling));

				for (unsigned block = 0; block < 96; ++block)
				{
					for (size_t i = 0; i < n; ++i)
					{
						if (block == 0)
						{
							x[i] = samples[i % 16];
							y[i] = samples[(i / 16) % 16];
						}
						else if (block < 49)
						{
							x[i] = bits<T>(static_cast<Word<T>>(g()));
							y[i] = bits<T>(static_cast<Word<T>>(g()));
						}
						else
						{
							x[i] = T(100) * std::generate_canonical<T, L::digits>(g);
							y[i] = T(.1) + T(4.4) * std::generate_canonical<T, L::digits>(g);
							if (!root && (g() & 1))
							{
								x[i] = -x[i];
							}
						}

						mpfr_set_d(a, x[i], MPFR_RNDN);
						mpfr_set_d(b, y[i], MPFR_RNDN);
						if (root)
						{
							mpfr_sqrt(r, a, rnd);
						}
						else
						{
							mpfr_fmod(r, a, b, rnd);
						}

						ref[i] = get_value<T>(r, rnd);
					}

					if (root)
					{
						independent::roots(ours.data(), x.data(), n);
						native::roots(standard.data(), x.data(), n);
					}
					else
					{
						independent::residues(ours.data(), x.data(), y.data(), n);
						native::residues(standard.data(), x.data(), y.data(), n);
					}

					for (size_t i = 0; i < n; ++i)
					{
						if (!match(ours[i], ref[i]) && ++own_diff == 1)
						{
							std::fprintf(stderr, "ccm %s inputs %a %a got %a expected %a\n", func, double(x[i]), double(y[i]), double(ours[i]), double(ref[i]));
						}

						if (!match(standard[i], ref[i]))
						{
							if (std_diff == 0)
							{
								std::printf(
									"native %s inputs %a %a got %a expected %a\n", func, double(x[i]), double(y[i]), double(standard[i]), double(ref[i]));
							}

							++std_diff;
							if (ref[i] == 0 && standard[i] == 0)
							{
								++sign_errors;
							}

							if (std::isnan(ref[i]) || std::isnan(standard[i]))
							{
								++nan_errors;
							}
						}

						++total;
					}
				}

				std::printf("%s,p%d,mode%d,%zu evaluations,%zu CCMath mismatches,%zu native mismatches\n", func, L::digits, mode, total, own_diff, std_diff);
				if (std_diff)
				{
					std::printf("native breakdown %zu zero signs, %zu NaNs, %zu other\n", sign_errors, nan_errors, std_diff - sign_errors - nan_errors);
				}

				ok = ok && own_diff == 0;
			}
		}

		mpfr_clears(a, b, r, (mpfr_ptr) nullptr);
		return std::fesetround(FE_TONEAREST) == 0 && ok;
	}
} // namespace

int main()
{
	const bool f = run<float>(), d = run<double>();
	return f && d ? 0 : 1;
}

/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#pragma once

#include "../../../__internal/config/abi.hpp"
#include "../../../__internal/config/arch/check_scalar_support.hpp"
#include "../../../__internal/cpp/cstdint.hpp"
#include "../../../__internal/cpp/limits.hpp"
#include "../../../__internal/cpp/type_traits.hpp"
#include "../../../__internal/predef/attributes/always_inline.hpp"
#include "../../../__internal/predef/attributes/never_inline.hpp"
#include "../../../__internal/predef/inline_asm.hpp"
#include "../../../__internal/predef/likely.hpp"
#include "../../../__internal/predef/unlikely.hpp"
#include "../../../__internal/support/bits.hpp"
#include "../../../__internal/support/fenv/fenv_support.hpp"
#include "../../../__internal/support/fp/fp_bits.hpp"
#include "../../../__internal/support/fp/range_result.hpp"
#include "../../../__internal/support/is_constant_evaluated.hpp"
#include "../../../__internal/types/int128_types.hpp"
#include "../../../__internal/types/normalized_float.hpp"
#include "../../../__internal/types/sign.hpp"

#if defined(CCMATH_HAS_SCALAR_SSE2) && (defined(_M_IX86) || defined(__i386__))
	#include <emmintrin.h>
#endif
#if defined(CCMATH_COMPILER_MSVC) && defined(CCM_TARGET_ARCH_X86_64) && _MSC_VER >= 1920 && !defined(CCM_CONFIG_FREESTANDING)
	#include <immintrin.h>
	#define CCMATH_HAS_UDIV128 1
#elif defined(CCMATH_COMPILER_MSVC) && defined(CCM_TARGET_ARCH_X86_32) && _MSC_VER >= 1920 && !defined(CCM_CONFIG_FREESTANDING)
	#include <immintrin.h>
	#define CCMATH_HAS_UDIV64 1
#endif
#include <cerrno>

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace impl
	{
		// For remquo the extra bits in the modulus let us recover the low quotient bits.
		template <int P, int Retained>
		constexpr cpp::uint64_t shifted_residue(cpp::uint64_t r, cpp::uint64_t modulus, int gap) noexcept
		{
			using Word		   = cpp::uint64_t;
			constexpr int bits = P + Retained;
			static_assert(bits < 64);
#ifdef CCMATH_HAS_UDIV64
			if constexpr (P == 24)
			{
				if (!support::is_constant_evaluated())
				{
					// Since r < 2m, the quotient fits in one word.
					constexpr int chunk = 32 - bits;
					const auto den		= static_cast<unsigned>(modulus);
					auto rem			= static_cast<unsigned>(r);

					if ((den & (den - 1)) == 0)
					{
						return gap >= bits ? 0 : (rem << gap) & (den - 1);
					}

					const unsigned normalized = den << chunk;
					unsigned unused			  = 0;
					const unsigned reciprocal = _udiv64(~(Word(normalized) << 32), normalized, &unused);

					for (;;)
					{
						const unsigned u = rem << (chunk - 1);
						const unsigned q = u + static_cast<unsigned>((Word(u) * reciprocal) >> 32);
						if (gap <= 31)
						{
							rem = (rem << gap) - (q >> (31 - gap)) * den;
							return rem >= den ? rem - den : rem;
						}

						rem = (rem << 31) - q * den;
						gap -= 31;
					}
				}
			}
#endif
			if (gap <= 64 - P)
			{
				return (r << gap) % modulus;
			}

			// Trailing zeros in the modulus can absorb the shift even when the dividend would overflow.
			if (gap < bits && ((modulus >> gap) << gap) == modulus)
			{
				return (r % (modulus >> gap)) << gap;
			}

			if ((modulus & (modulus - 1)) == 0)
			{
				return gap >= bits ? 0 : (r << gap) & (modulus - 1);
			}

#if defined(CCM_TYPES_HAS_INT128) || defined(CCMATH_HAS_UDIV128)
			if (!support::is_constant_evaluated())
			{
				// For u < D, the low word of floor((2^128 - 1) / D) gives a quotient estimate at most one too small.
				constexpr int chunk	  = 64 - bits;
				const Word normalized = modulus << chunk;
	#if defined(CCM_TYPES_HAS_INT128)
				const Word reciprocal = static_cast<Word>(~types::uint128_t{0} / normalized);
	#else
				Word unused{};
				const Word reciprocal = _udiv128(~normalized, ~Word{0}, normalized, &unused);
	#endif
				for (;;)
				{
					const Word u = r << (chunk - 1);
	#if defined(CCM_TYPES_HAS_INT128)
					const Word high = static_cast<Word>((types::uint128_t{u} * reciprocal) >> 64);
	#else
					Word high{};
					_umul128(u, reciprocal, &high); // NOLINT(bugprone-unused-return-value)
	#endif
					const Word q = u + high;

					// The provisional remainder stays below 2m even if both terms wrap.
					if (gap <= 63)
					{
						r = (r << gap) - (q >> (63 - gap)) * modulus;
						return r >= modulus ? r - modulus : r;
					}

					// Keeping one extra bit avoids a conditional subtraction on each iteration.
					r = (r << 63) - q * modulus;
					gap -= 63;
				}
			}
#endif
			// Rounding the divisor up and r down to 32 bits changes the quotient estimate by less than one after a 28-bit shift.
			constexpr int discard = bits > 32 ? bits - 32 : 0;
			constexpr int shift	  = discard ? 28 : 62 - bits;
			const Word upper	  = (modulus >> discard) + (discard != 0);
			const Word inverse	  = (~Word{0} >> 1) / upper;

			while (gap > shift)
			{
				const Word q = ((r >> discard) * inverse) >> (63 - shift);
				r			 = (r << shift) - q * modulus;
				gap -= shift;
			}

			const Word q = ((r >> discard) * inverse) >> (63 - gap);
			r			 = (r << gap) - q * modulus;
			return r >= modulus ? r - modulus : r;
		}

		// Subnormals and the first normal binade share the same integer scale.
		template <bool Nearest, typename T>
		CCM_ALWAYS_INLINE constexpr T reduce_tiny(support::fp::FPBits<T> xb, support::fp::FPBits<T> yb, int * quotient) noexcept
		{
			using Bits		= support::fp::FPBits<T>;
			using Storage	= typename Bits::storage_type;
			const Storage a = xb.abs().uintval(), b = yb.abs().uintval();
			Storage mag	 = a % b;
			Storage sign = xb.uintval() & Bits::sign_mask;
			if constexpr (Nearest)
			{
				const Storage q = a / b;
				const bool up	= 2 * mag + (q & 1) > b;
				if (up)
				{
					sign ^= Bits::sign_mask;
					mag = b - mag;
				}

				if (quotient != nullptr)
				{
					const int low = static_cast<int>((q + static_cast<Storage>(up)) & 7);
					*quotient	  = xb.sign() == yb.sign() ? low : -low;
				}
			}

			return Bits(sign | mag).get_val();
		}

#if defined(CCM_TYPES_HAS_INT128)
		// The quotient fits in one word since the high word is less than m.
	#if defined(CCMATH_HAS_SCALAR_X87) && defined(__x86_64__)
		[[nodiscard]] CCM_ALWAYS_INLINE cpp::uint64_t divide_wide(types::uint128_t value, cpp::uint64_t m) noexcept
		{
			using Word = cpp::uint64_t;
			Word discard, r;
			__asm__("div{q} %4" : "=a"(discard), "=d"(r) : "a"(static_cast<Word>(value)), "d"(static_cast<Word>(value >> 64)), "r"(m) : "cc");
			return r;
		}
	#endif

		[[nodiscard]] constexpr cpp::uint64_t shifted_residue_64(cpp::uint64_t a, cpp::uint64_t m, int gap) noexcept
		{
			using Word		  = cpp::uint64_t;
			using Wide		  = types::uint128_t;
			const auto reduce = [m](Wide n) constexpr
			{
	#if defined(CCMATH_HAS_SCALAR_X87) && defined(__x86_64__)
				if (!support::is_constant_evaluated())
				{
					return divide_wide(n, m);
				}
	#endif
				return static_cast<Word>(n % m);
			};

			// Both significands have 64 bits so a < 2m.
			if (m == (Word{1} << 63)) // Power-of-two divisor.
			{
				return gap >= 63 ? 0 : (a << gap) & (m - 1);
			}

			if (a >= m) // One subtraction reduces a below m.
			{
				a -= m;
			}

			if (a == 0) // Further shifts preserve a zero residue.
			{
				return 0;
			}

			if (gap <= 512) // At most eight 64-bit reductions.
			{
				while (gap > 0)
				{
					const int step = gap < 64 ? gap : 64;
					a			   = reduce(Wide{a} << step);
					gap -= step;
				}

				return a;
			}

			// Double the residue modulo m by subtracting the distance to m when adding would overflow.
			unsigned shift = 0;
			while ((gap >> shift) >= 64)
			{
				++shift;
			}

			Word factor = Word{1} << (gap >> shift);
			while (shift != 0)
			{
				--shift;
				factor = reduce(Wide{factor} * factor);
				if (((gap >> shift) & 1) != 0)
				{
					factor = factor >= m - factor ? factor - (m - factor) : factor + factor;
				}
			}

			return reduce(Wide{a} * factor);
		}
#endif

		template <bool Nearest, typename T>
		CCM_NEVER_INLINE constexpr T reduce_finite(support::fp::FPBits<T> xb, support::fp::FPBits<T> yb, int * quotient) noexcept
		{
			using Bits	  = support::fp::FPBits<T>;
			using Storage = typename Bits::storage_type;
			using UInt	  = cpp::conditional_t<(sizeof(Storage) < sizeof(cpp::uint64_t)), cpp::uint64_t, Storage>;

			using Normal		   = types::NormalizedFloat<T>;
			const auto nx		   = Normal::from_finite_nonzero(xb);
			const auto ny		   = Normal::from_finite_nonzero(yb);
			constexpr int retained = Nearest ? 3 : 0;
			constexpr int chunk	   = (sizeof(UInt) == 8 ? 64 : Bits::storage_length) - Bits::fraction_length - 1 - retained;
			static_assert(chunk > 0);
			int gap = nx.exponent - ny.exponent;
			if (gap < 0)
			{
				if constexpr (Nearest)
				{
					if (gap == -1 && nx.mantissa > ny.mantissa)
					{
						if (quotient != nullptr)
						{
							*quotient = nx.sign == ny.sign ? 1 : -1;
						}

						// Even for normal inputs the difference can be subnormal. Subtract in units of ulp(x) to avoid DAZ and FTZ.
						const auto distance = ny.mantissa - (nx.mantissa - ny.mantissa);
						const auto sign		= nx.sign.is_neg() ? types::Sign::POS : types::Sign::NEG;
						return static_cast<T>(types::NormalizedFloat<T>(sign, nx.exponent, distance));
					}
				}

				return xb.get_val();
			}

			const UInt divisor = ny.mantissa;
			const UInt modulus = divisor << retained;
			UInt r			   = nx.mantissa;
			if constexpr (sizeof(UInt) == 8)
			{
				r = shifted_residue<Bits::fraction_length + 1, retained>(r, modulus, gap);
			}
#if defined(CCM_TYPES_HAS_INT128)
			else if constexpr (Bits::fraction_length == 63)
			{
				// Reserve the last k shifts for quotient bits since (n mod d) * 2^k = (n * 2^k) mod (d * 2^k).
				if (gap < retained)
				{
					r <<= gap;
				}
				else
				{
					r = UInt(shifted_residue_64(static_cast<cpp::uint64_t>(r), static_cast<cpp::uint64_t>(divisor), gap - retained)) << retained;
				}
			}
#endif
			else
			{
				while (gap > 0 && r != 0)
				{
					const int step = gap < chunk ? gap : chunk;
					r			   = (r << step) % modulus;
					gap -= step;
				}
			}
			bool negative = xb.is_neg();
			if constexpr (Nearest)
			{
				// We only need p + 3 bits here so a 32-bit divide suffices for binary32.
				const Storage residue = static_cast<Storage>(r);
				int q				  = static_cast<int>(residue / ny.mantissa);
				r					  = residue % ny.mantissa;
				const UInt distance	  = divisor - r;
				if (r > distance || (r == distance && (q & 1) != 0))
				{
					r		 = distance;
					negative = !negative;
					q		 = (q + 1) & 7;
				}

				if (quotient != nullptr)
				{
					*quotient = nx.sign == ny.sign ? q : -q;
				}
			}
			else if (r >= divisor)
			{
				r -= divisor;
			}
			const auto sign = negative ? types::Sign::NEG : types::Sign::POS;
			return r == 0 ? Bits::zero(sign).get_val() : static_cast<T>(types::NormalizedFloat<T>(sign, ny.exponent, static_cast<Storage>(r)));
		}

		// Passing the encodings by reference lets MSVC use one DIV for both outputs.
		template <bool Nearest, typename T>
		CCM_ALWAYS_INLINE constexpr T reduce_classified(const support::fp::FPBits<T> & xb, const support::fp::FPBits<T> & yb, int * quotient) noexcept
		{
			using Bits	  = support::fp::FPBits<T>;
			using Storage = typename Bits::storage_type;
			if (quotient != nullptr)
			{
				*quotient = 0;
			}

			if (xb.is_nan() || yb.is_nan())
			{
				return support::fp::nan_from_inputs(xb.get_val(), yb.get_val());
			}

			if (xb.is_inf() || yb.is_zero())
			{
				support::fenv::report_error(EDOM, CCM_FE_INVALID);
				return Bits::quiet_nan(support::fp::deterministic_math ? types::Sign::POS : types::Sign::NEG).get_val();
			}

			if (xb.is_zero() || yb.is_inf())
			{
				return xb.get_val();
			}

			if constexpr (sizeof(Storage) <= 8)
			{
				const Storage a = xb.abs().uintval();
				const Storage b = yb.abs().uintval();
				if ((a | b) < (Storage(2) << Bits::fraction_length))
				{
					return reduce_tiny<Nearest>(xb, yb, quotient);
				}
			}

			return reduce_finite<Nearest>(xb, yb, quotient);
		}

		// Reclassifying the x87 operands would spill both integer registers.
		template <bool Nearest, class T>
		CCM_NEVER_INLINE constexpr T reduce_large(T x, T y, int * quotient) noexcept
		{
			return reduce_classified<Nearest>(support::fp::FPBits<T>(x), support::fp::FPBits<T>(y), quotient);
		}

#if defined(CCMATH_HAS_SCALAR_SSE2) && (defined(_M_IX86) || defined(__i386__))
		// Keeping the residual in SSE2 avoids 64-bit division and conversion helpers on Win32.
		template <bool Nearest, class T>
		CCM_ALWAYS_INLINE T reduce_binary64_x86(T x, T y, int * quotient) noexcept
		{
			using Half = cpp::uint32_t;

			const auto xs = _mm_set_sd(static_cast<double>(x)), ys = _mm_set_sd(static_cast<double>(y));
			const auto sign = _mm_set_sd(-0.);
			const auto a = _mm_andnot_pd(sign, xs), b = _mm_andnot_pd(sign, ys);
			const Half hx = static_cast<Half>(_mm_cvtsi128_si32(_mm_srli_epi64(_mm_castpd_si128(a), 36)));
			const Half hy = static_cast<Half>(_mm_cvtsi128_si32(_mm_srli_epi64(_mm_castpd_si128(b), 36)));
			const Half ex = hx >> 16, ey = hy >> 16;
			const Half shift = ex - ey;
			if (CCM_LIKELY(ey >= 53 && ex < 2046 && shift <= 14))
			{
				// Using the top 17 bits can overestimate the quotient by one. Leave out the last binade so the product still fits.
				constexpr Half bit = 1u << 16;
				const Half upper   = ((hx & (bit - 1)) + bit + 1u) << shift;
				const Half lower   = (hy & (bit - 1)) | bit;
				const int n		   = static_cast<int>(upper / lower);
				const auto q	   = _mm_cvtsi32_sd(_mm_setzero_pd(), n);
				const auto high	   = _mm_and_pd(b, _mm_castsi128_pd(_mm_set1_epi64x(-0x4000000LL)));
				const auto low	   = _mm_sub_sd(b, high);
				const auto t	   = _mm_sub_sd(_mm_sub_sd(a, _mm_mul_sd(q, high)), _mm_mul_sd(q, low));
				__m128d r{};
				if constexpr (Nearest)
				{
					const auto mag		 = _mm_andnot_pd(sign, t);
					const auto half		 = _mm_mul_sd(b, _mm_set_sd(.5));
					const auto odd		 = _mm_castsi128_pd(_mm_set1_epi32(-(n & 1)));
					const auto correct	 = _mm_or_pd(_mm_cmpgt_sd(mag, half), _mm_and_pd(odd, _mm_cmpeq_sd(mag, half)));
					const auto direction = _mm_and_pd(sign, t);
					r					 = _mm_sub_sd(t, _mm_and_pd(correct, _mm_or_pd(b, direction)));
					if (quotient != nullptr)
					{
						const int change   = (_mm_movemask_pd(correct) & 1) * (1 - 2 * _mm_movemask_pd(direction));
						const int low_bits = (n + change) & 7;
						*quotient		   = _mm_movemask_pd(_mm_xor_pd(xs, ys)) ? -low_bits : low_bits;
					}
				}
				else
				{
					r = _mm_add_sd(t, _mm_and_pd(b, _mm_cmplt_sd(t, _mm_setzero_pd())));
				}

				const auto fixed = _mm_andnot_pd(_mm_cmpeq_sd(r, _mm_setzero_pd()), r);
				return _mm_cvtsd_f64(_mm_xor_pd(fixed, _mm_and_pd(sign, xs)));
			}

			if (ex < ey && ey > (Nearest ? 53u : 1u) && ey < 2047)
			{
				if constexpr (Nearest)
				{
					if (ex + 1 == ey && _mm_comigt_sd(a, _mm_mul_sd(b, _mm_set_sd(.5))))
					{
						if (quotient != nullptr)
						{
							*quotient = _mm_movemask_pd(_mm_xor_pd(xs, ys)) ? -1 : 1;
						}

						return _mm_cvtsd_f64(_mm_xor_pd(_mm_sub_sd(a, b), _mm_and_pd(xs, sign)));
					}

					if (quotient != nullptr)
					{
						*quotient = 0;
					}
				}

				return x;
			}

			return reduce_large<Nearest>(x, y, quotient);
		}
#endif

#ifdef CCMATH_HAS_SCALAR_X87
		// FPREM and FPREM1 finish in one step for gaps below 64. The exponent cutoff keeps even the smallest difference normal.
		template <bool Nearest>
		[[nodiscard]] CCM_ALWAYS_INLINE long double x87_remainder(long double x, long double y, int * quotient) noexcept
		{
			using Bits = support::fp::FPBits<long double>;
			const Bits xb(x), yb(y);

			// Some x87 emulators return the right FPREM1 residue but clear the quotient bits.
			if (quotient != nullptr)
			{
				return reduce_classified<Nearest>(xb, yb, quotient);
			}

			const unsigned xe = xb.get_biased_exponent(), ye = yb.get_biased_exponent();
			const int gap = static_cast<int>(xe) - static_cast<int>(ye);
			if (CCM_LIKELY(xe < 0x7fffU && ye - 65U < 0x7fffU - 65 && gap < (Nearest ? 63 : 64) &&
						   (static_cast<cpp::uint64_t>(xb.uintval() & yb.uintval()) >> 63) != 0))
			{
				if (gap < (Nearest ? -1 : 0))
				{
					return x;
				}

				long double r;
				if constexpr (Nearest)
				{
					CCM_INLINE_ASM("fprem1" : "=t"(r) : "0"(x), "u"(y));
				}
				else
				{
					CCM_INLINE_ASM("fprem" : "=t"(r) : "0"(x), "u"(y));
				}

				return r;
			}

			return reduce_large<Nearest>(x, y, nullptr);
		}
#endif

		template <bool Nearest, typename T>
		CCM_ALWAYS_INLINE constexpr T remainder_kernel(T x, T y, int * quotient = nullptr) noexcept
		{
			using Bits = support::fp::FPBits<T>;
#ifdef CCMATH_HAS_SCALAR_X87
			if constexpr (cpp::is_same_v<T, long double>)
			{
				if (!support::is_constant_evaluated())
				{
					return x87_remainder<Nearest>(x, y, quotient);
				}
			}
#endif
			if constexpr (cpp::numeric_limits<T>::digits <= 53)
			{
				using UInt					= typename Bits::storage_type;
				using Int					= cpp::make_signed_t<UInt>;
				constexpr int fraction		= Bits::fraction_length;
				constexpr UInt implicit_bit = UInt(1) << fraction;
				constexpr UInt limit		= Bits::exponent_mask;
				const Bits xb(x);
				const Bits yb(y);
				const UInt ax = xb.abs().uintval();
				const UInt ay = yb.abs().uintval();

				// Nearest-even can subtract across a binade boundary where the spacing below y is half as large.
				constexpr UInt smallest = implicit_bit * (fraction + (Nearest ? 2 : 1));
#if defined(CCMATH_HAS_SCALAR_SSE2) && (defined(_M_IX86) || defined(__i386__))
				if constexpr (sizeof(T) == 8)
				{
					if (!support::is_constant_evaluated())
					{
						return reduce_binary64_x86<Nearest>(x, y, quotient);
					}
				}
#endif
				if (ax < ay)
				{
					if constexpr (Nearest)
					{
						if (ay < limit && ay - ax >= implicit_bit)
						{
							if (quotient != nullptr)
							{
								*quotient = 0;
							}

							return x;
						}

						if (ay - smallest >= limit - smallest)
						{
							return reduce_large<Nearest>(x, y, quotient);
						}

						if (quotient != nullptr)
						{
							*quotient = xb.sign() == yb.sign() ? 1 : -1;
						}

						const UInt signed_y = ay | (xb.uintval() & Bits::sign_mask);
						return x - Bits(signed_y).get_val();
					}
					else
					{
						if (CCM_UNLIKELY(ay > limit))
						{
							return reduce_large<Nearest>(x, y, quotient);
						}

						return x;
					}
				}

				if (CCM_LIKELY(ax < limit && ay >= smallest))
				{
					// The quotient is one here. The subtraction is exact by Sterbenz's lemma and the lower bound on y keeps the difference normal.
					if constexpr (!Nearest && sizeof(T) == 4)
					{
						if (CCM_UNLIKELY(ax - ay < implicit_bit / 4))
						{
							// Downward rounding can give an exact multiple the wrong zero sign.
							if (ax == ay)
							{
								return Bits(xb.uintval() & Bits::sign_mask).get_val();
							}

							const UInt signed_y = ay | (xb.uintval() & Bits::sign_mask);
							return x - Bits(signed_y).get_val();
						}
					}

					using Wide				= cpp::conditional_t<(sizeof(void *) >= 8), cpp::uint64_t, UInt>;
					const UInt gap			= (ax >> fraction) - (ay >> fraction);
					constexpr UInt word_gap = cpp::numeric_limits<Wide>::digits - fraction - 1;

#ifdef CCMATH_HAS_UDIV128
					// Making max_gap const would allow trial constant evaluation.
					UInt max_gap = word_gap;
					if (!support::is_constant_evaluated())
					{
						max_gap = 63;
					}

#elif defined(CCMATH_HAS_UDIV64)
					UInt max_gap = sizeof(UInt) == 8 ? 31 : word_gap;
					if constexpr (sizeof(UInt) == 4)
					{
						if (!support::is_constant_evaluated())
						{
							max_gap = 31;
						}
					}

#else
					constexpr UInt max_gap = sizeof(UInt) == 8 ? 31 : word_gap;
#endif

					if (CCM_LIKELY(gap <= max_gap))
					{
						const Wide mantissa	 = (ax & Bits::fraction_mask) | implicit_bit;
						const Wide numerator = mantissa << gap;
						const UInt divisor	 = (ay & Bits::fraction_mask) | implicit_bit;
						Wide q				 = 0;
						UInt residue		 = 0;
						if (CCM_LIKELY(gap <= word_gap))
						{
							residue = static_cast<UInt>(numerator % divisor);
							if constexpr (Nearest)
							{
								q = numerator / divisor;
							}
						}

#ifdef CCMATH_HAS_UDIV128
						else
						{
							// The upper word is less than the divisor since mantissa < 2 * divisor and gap <= 63.
							Wide rem = 0;
							q		 = _udiv128(mantissa >> (64 - gap), numerator, divisor, &rem);
							residue	 = static_cast<UInt>(rem);
						}
#else
	#ifdef CCMATH_HAS_UDIV64
						else if constexpr (sizeof(UInt) == 4)
						{
							q = _udiv64((static_cast<cpp::uint64_t>(mantissa >> (32 - gap)) << 32) | numerator, divisor, &residue);
						}
	#endif
						else if constexpr (sizeof(UInt) == 8)
						{
							// Dropping 20 bits can overestimate the quotient by one. The sign bit tells us when to correct it.
							const Wide guess = ((mantissa << 11) >> (31 - gap)) / (divisor >> 20);
							const Wide diff	 = numerator - guess * divisor;
							const Wide over	 = diff >> 63;
							residue			 = diff + (divisor & (Wide(0) - over));
							q				 = guess - over;
						}
#endif
						Int value = static_cast<Int>(residue);
						if constexpr (Nearest)
						{
							const bool round_up = residue * 2 + (q & 1) > divisor;
							value -= round_up ? static_cast<Int>(divisor) : 0;
							if (quotient != nullptr)
							{
								const int low = static_cast<int>((q + static_cast<UInt>(round_up)) & 7);
								*quotient	  = xb.sign() == yb.sign() ? low : -low;
							}
						}
#if defined(_M_IX86)
						// MSVC's __ltod3 can convert integer zero to -0 when rounding downward.
						if constexpr (sizeof(Int) == 8)
						{
							if (value == 0)
							{
								return Bits(xb.uintval() & Bits::sign_mask).get_val();
							}
						}
#endif
						if constexpr (!Nearest && sizeof(T) == 4)
						{
							if (value == 0)
							{
								return Bits(xb.uintval() & Bits::sign_mask).get_val();
							}
						}

						const UInt scale = ((ay & Bits::exponent_mask) - implicit_bit * fraction) | (xb.uintval() & Bits::sign_mask);
						return static_cast<T>(value) * Bits(scale).get_val();
					}
				}
			}

			return reduce_large<Nearest>(x, y, quotient);
		}
	} // namespace impl

CCM_END_INTERNAL_NAMESPACE

#undef CCMATH_HAS_UDIV128
#undef CCMATH_HAS_UDIV64

/// \endcond

/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

// Code borrowed from LLVM with heavy modifications done for ccmath to allow for both cross-platform and cross-compiler support.
// https://github.com/llvm/llvm-project/

#pragma once

#include "../config/abi.hpp"
#include "../cpp/cstdint.hpp"
#include "../cpp/limits.hpp"
#include "../cpp/type_traits.hpp"

// ReSharper disable once CppUnusedIncludeDirective - compiler.hpp is used in the code below.
#include "../config/arch/targets/x86.hpp"
#include "../config/compiler.hpp"
#include "../config/freestanding.hpp"
#include "../config/type_support.hpp"
#include "../math/accel/simd/word_ops.hpp"
#ifdef CCMATH_COMPILER_CLANG
	#include "../predef/assume.hpp"
#endif
#include "../predef/unlikely.hpp" // IWYU pragma: keep
#include "../support/bit_cast.hpp"
#include "../support/bits.hpp"
#include "../support/endian.hpp"
#include "../support/fenv/fenv_support.hpp"
#include "../support/fenv/host_fenv.hpp" // IWYU pragma: keep
#include "../support/integral_constant.hpp"
#include "../support/is_constant_evaluated.hpp"
#include "../support/math_support.hpp"
#include "../support/type_traits.hpp"
#include "optional.hpp"

#include <cerrno>
#include <climits>
#include <limits>

#if defined(CCMATH_COMPILER_MSVC) && defined(CCM_TARGET_ARCH_X86_64) && !defined(CCM_CONFIG_FREESTANDING)
	#include <intrin.h>
#endif

#if defined(_MSC_VER) && !defined(__clang__)
	#include "../predef/compiler_suppression/msvc_compiler_suppression.hpp"
CCM_DISABLE_MSVC_WARNING(4702) // 4702: unreachable code
#endif

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace types
	{
		namespace multiword
		{

			template <typename T>
			struct half_width;

			template <>
			struct half_width<cpp::uint16_t> : support::traits::type_identity<cpp::uint8_t>
			{};

			template <>
			struct half_width<cpp::uint32_t> : support::traits::type_identity<cpp::uint16_t>
			{};

#ifdef CCM_TYPES_HAS_INT64
			template <>
			struct half_width<cpp::uint64_t> : support::traits::type_identity<cpp::uint32_t>
			{};

	#ifdef CCM_TYPES_HAS_INT128
			template <>
			struct half_width<__uint128_t> : support::traits::type_identity<cpp::uint64_t>
			{};
	#endif
#endif

			template <typename T>
			using half_width_t = typename half_width<T>::type;

			template <typename T>
			struct DoubleWide final
			{
				T words[2];

				constexpr DoubleWide(T lo, T hi) : words{lo, hi} {}

				constexpr T operator[](cpp::size_t index) const
				{
					return words[index];
				}
			};

			template <typename T>
			constexpr DoubleWide<half_width_t<T>> split(T value)
			{
				static_assert(support::traits::ccm_is_unsigned_v<T>);
				using half_type = half_width_t<T>;
				return {static_cast<half_type>(value), static_cast<half_type>(value >> cpp::numeric_limits<half_type>::digits)};
			}

			template <typename T>
			constexpr T lo(const DoubleWide<T> & value)
			{
				return value[0];
			}

			template <typename T>
			constexpr T hi(const DoubleWide<T> & value)
			{
				return value[1];
			}

			template <typename T>
			constexpr half_width_t<T> lo(T value)
			{
				return lo(split<T>(value));
			}

			template <typename T>
			constexpr half_width_t<T> hi(T value)
			{
				return hi(split<T>(value));
			}

			template <typename word>
			constexpr DoubleWide<word> mul2(word lhs, word rhs)
			{
#if defined(CCMATH_COMPILER_MSVC) && defined(CCM_TARGET_ARCH_X86_64) && !defined(CCM_CONFIG_FREESTANDING)
				if constexpr (cpp::is_same_v<word, cpp::uint64_t>)
				{
					if (!support::is_constant_evaluated())
					{
						cpp::uint64_t upper{};
						const auto lower = _umul128(lhs, rhs, &upper);
						return {lower, upper};
					}
				}
#endif
				if constexpr (cpp::is_same_v<word, cpp::uint8_t>)
				{
					return split<cpp::uint16_t>(static_cast<cpp::uint16_t>(lhs) * static_cast<cpp::uint16_t>(rhs));
				}
				else if constexpr (cpp::is_same_v<word, cpp::uint16_t>)
				{
					return split<cpp::uint32_t>(static_cast<cpp::uint32_t>(lhs) * static_cast<cpp::uint32_t>(rhs));
				}
#ifdef CCM_TYPES_HAS_INT64
				else if constexpr (cpp::is_same_v<word, cpp::uint32_t>)
				{
					return split<cpp::uint64_t>(static_cast<cpp::uint64_t>(lhs) * static_cast<cpp::uint64_t>(rhs));
				}
#endif
#ifdef CCM_TYPES_HAS_INT128
				else if constexpr (cpp::is_same_v<word, cpp::uint64_t>)
				{
					return split<__uint128_t>(__uint128_t(lhs) * __uint128_t(rhs));
				}
#endif
				else
				{
					// When dealing with an unknown type, this section performs a single-digit multiplication with 'lhs' and 'rhs' of type 'word'.
					// It splits 'lhs' and 'rhs' into half-words and executes a classic long multiplication,
					// treating 'lhs' and 'rhs' as two-digit numbers.
					//
					//    lhs      lhs_hi lhs_lo
					//  x rhs => x rhs_hi rhs_lo
					//    result from the four partial products
					//
					// We convert 'lo' and 'hi' from 'half_word' to 'word' to prevent overflow during multiplication.

					using half_word	  = half_width_t<word>;
					const auto shiftl = [](word value) -> word
					{
						return value << cpp::numeric_limits<half_word>::digits;
					};

					const auto shiftr = [](word value) -> word
					{
						return value >> cpp::numeric_limits<half_word>::digits;
					};

					const word lhs_lo	= lo(lhs);
					const word rhs_lo	= lo(rhs);
					const word lhs_hi	= hi(lhs);
					const word rhs_hi	= hi(rhs);
					const word step1	= rhs_lo * lhs_lo; // Won't overflow
					const word step2	= rhs_lo * lhs_hi; // Won't overflow
					const word step3	= rhs_hi * lhs_lo; // Won't overflow
					const word step4	= rhs_hi * lhs_hi; // Won't overflow
					word lo_digit		= step1;
					word hi_digit		= step4;
					const word no_carry = 0;
					word carry			= 0;
					word _				= 0; // Placeholder variable for add_with_carry
					lo_digit			= support::add_with_carry<word>(lo_digit, shiftl(step2), no_carry, carry);
					hi_digit			= support::add_with_carry<word>(hi_digit, shiftr(step2), carry, _);
					lo_digit			= support::add_with_carry<word>(lo_digit, shiftl(step3), no_carry, carry);
					hi_digit			= support::add_with_carry<word>(hi_digit, shiftr(step3), carry, _);
					return DoubleWide<word>(lo_digit, hi_digit);
				}
			}

			template <typename Function, typename word, cpp::size_t N, cpp::size_t M>
			constexpr word inplace_binop(Function op_with_carry, word (&dst)[N], const word (&rhs)[M])
			{
				static_assert(N >= M);
				word carry_out = 0;

				for (cpp::size_t i = 0; i < N; ++i)
				{
					const bool has_rhs_value = i < M;
					const word rhs_value	 = has_rhs_value ? rhs[i] : 0;
					const word carry_in		 = carry_out;
					dst[i]					 = op_with_carry(dst[i], rhs_value, carry_in, carry_out);

					// Stop early if 'rhs' is exhausted and no carry remains to be propagated.
					if (!has_rhs_value && carry_out == 0)
					{
						break;
					}
				}

				return carry_out;
			}

			template <typename word, cpp::size_t N, cpp::size_t M>
			constexpr word add_with_carry(word (&dst)[N], const word (&rhs)[M])
			{
				return inplace_binop(support::add_with_carry<word>, dst, rhs);
			}

			template <typename word, cpp::size_t N, cpp::size_t M>
			constexpr word sub_with_borrow(word (&dst)[N], const word (&rhs)[M])
			{
				return inplace_binop(support::sub_with_borrow<word>, dst, rhs);
			}

			template <typename word, cpp::size_t N>
			constexpr word mul_add_with_carry(word (&dst)[N], word b, word c)
			{
				return add_with_carry(dst, mul2(b, c).words);
			}

			template <typename T>
			struct Accumulator final
			{
				T words[2]{};

				constexpr T advance(T carry_in)
				{
					auto result = words[0];
					words[0]	= words[1];
					words[1]	= carry_in;
					return result;
				}

				constexpr T sum() const
				{
					return words[0];
				}

				constexpr T carry() const
				{
					return words[1];
				}
			};

			template <typename word, cpp::size_t N>
			constexpr word scalar_multiply_with_carry(word (&dst)[N], word x)
			{
				Accumulator<word> acc;

				for (auto & val : dst)
				{
					const word carry = mul_add_with_carry(acc.words, val, x);
					val				 = acc.advance(carry);
				}

				return acc.sum();
			}

			template <typename word, cpp::size_t O, cpp::size_t M, cpp::size_t N>
			constexpr word multiply_with_carry(word (&dst)[O], const word (&lhs)[M], const word (&rhs)[N])
			{
				static_assert(O >= M + N);
				Accumulator<word> acc;

				for (cpp::size_t i = 0; i < O; ++i)
				{
					const cpp::size_t lower_idx = i < N ? 0 : i - N + 1;
					const cpp::size_t upper_idx = i < M ? i : M - 1;
					word carry					= 0;

					for (cpp::size_t j = lower_idx; j <= upper_idx; ++j)
					{
						carry += mul_add_with_carry(acc.words, lhs[j], rhs[i - j]);
					}

					dst[i] = acc.advance(carry);
				}

				return acc.carry();
			}

			template <typename word, cpp::size_t N>
			constexpr void quick_mul_hi(word (&dst)[N], const word (&lhs)[N], const word (&rhs)[N])
			{
				Accumulator<word> acc;
				word carry = 0;

				// Initial accumulation for elements at N - 1 in the full product.
				for (cpp::size_t i = 0; i < N; ++i)
				{
					carry += mul_add_with_carry(acc.words, lhs[i], rhs[N - 1 - i]);
				}

				// Accumulate and propagate carry for the remaining elements.
				for (cpp::size_t i = N; i < (2 * N) - 1; ++i)
				{
					acc.advance(carry);
					carry = 0;

					for (cpp::size_t j = i - N + 1; j < N; ++j)
					{
						carry += mul_add_with_carry(acc.words, lhs[j], rhs[i - j]);
					}

					dst[i - N] = acc.sum();
				}

				dst[N - 1] = acc.carry();
			}

			template <typename word, cpp::size_t N>
			constexpr bool is_negative(const word (&array)[N])
			{
				using signed_word = cpp::make_signed_t<word>;
				return support::bit_cast<signed_word>(array[N - 1]) < 0;
			}

			enum class Direction : cpp::uint8_t
			{
				eLeft,
				eRight,
			};

			// 'offset' must be less than TOTAL_BITS (sizeof(word) * CHAR_BIT * N).
			template <Direction direction, bool is_signed, typename word, cpp::size_t N>
			constexpr void shift(word (&array)[N], cpp::size_t offset)
			{
				static_assert(direction == Direction::eLeft || direction == Direction::eRight);
				constexpr cpp::size_t WORD_BITS = cpp::numeric_limits<word>::digits;

#ifdef CCM_TYPES_HAS_INT128
				if constexpr (N * WORD_BITS == 128 && helpers::endian::native == helpers::endian::little)
				{
					using ShiftType = cpp::conditional_t<is_signed && direction == Direction::eRight, __int128_t, __uint128_t>;
					auto shifted	= support::bit_cast<ShiftType>(array);
					if constexpr (direction == Direction::eLeft)
					{
						shifted <<= offset;
					}
					else
					{
						shifted >>= offset;
					}

					for (cpp::size_t i = 0; i < N; ++i)
					{
						array[i] = static_cast<word>(static_cast<__uint128_t>(shifted) >> (i * WORD_BITS));
					}

					return;
				}
#endif

				if (CCM_UNLIKELY(offset == 0))
				{
					return;
				}

				const bool is_neg = is_signed && is_negative(array);
				constexpr auto at = [](cpp::size_t index) -> int
				{
					// Reverse iteration when the direction is LEFT.
					if constexpr (direction == Direction::eLeft)
					{
						return static_cast<int>(N) - static_cast<int>(index) - 1;
					}

					return static_cast<int>(index);
				};

				const auto safe_get_at = [&](cpp::size_t index) -> word
				{
					// Return appropriate value for out-of-bound elements.
					const int i = at(index);
					if (i < 0)
					{
						return 0;
					}

					if (i >= static_cast<int>(N))
					{
						return is_neg ? static_cast<word>(-1) : 0;
					}

					return array[static_cast<cpp::size_t>(i)];
				};

				const cpp::size_t index_offset = offset / WORD_BITS;
				const cpp::size_t bit_offset   = offset % WORD_BITS;

#ifdef CCMATH_COMPILER_CLANG
				CCM_ASSUME(index_offset < N);
#endif

				for (cpp::size_t index = 0; index < N; ++index)
				{
					const word part1 = safe_get_at(index + index_offset);
					const word part2 = safe_get_at(index + index_offset + 1);
					word & dst		 = array[static_cast<cpp::size_t>(at(index))];
					if (bit_offset == 0)
					{
						dst = part1;
					} // No crosstalk between parts.
					else if constexpr (direction == Direction::eLeft)
					{
						dst = (part1 << bit_offset) | (part2 >> (WORD_BITS - bit_offset));
					}
					else
					{
						dst = (part1 >> bit_offset) | (part2 << (WORD_BITS - bit_offset));
					}
				}
			}

			// Internal implementations for specializations for counting leading and trailing zeros and ones
			template <Direction from, typename Word, cpp::size_t N>
			constexpr int count_bits(const Word (&words)[N], int (*count_word)(Word))
			{
				int bit_count = 0;

				for (cpp::size_t i = 0; i < N; ++i)
				{
					const auto index	 = from == Direction::eLeft ? N - i - 1 : i;
					const int word_count = count_word(words[index]);
					bit_count += word_count;

					if (word_count != cpp::numeric_limits<Word>::digits)
					{
						break;
					}
				}

				return bit_count;
			}

			template <typename Word, cpp::size_t N>
			constexpr int countl_zero(const Word (&words)[N])
			{
				return count_bits<Direction::eLeft>(words, support::countl_zero);
			}
		} // namespace multiword

		template <cpp::size_t Bits, bool Signed, typename WordType = cpp::uint64_t>
		struct BigInt // NOLINT(cppcoreguidelines-special-member-functions)
		{
		private:
			static_assert(support::traits::ccm_is_unsigned_v<WordType>, "WordType must be unsigned integer!");

			struct Division
			{
				BigInt quotient;
				BigInt remainder;
			};

			struct UnsignedDivision
			{
				BigInt<Bits, false, WordType> quotient;
				BigInt<Bits, false, WordType> remainder;
			};

		public:
			using word_type		= WordType;
			using unsigned_type = BigInt<Bits, false, word_type>;
			using signed_type	= BigInt<Bits, true, word_type>;

			static constexpr bool SIGNED		   = Signed;
			static constexpr cpp::size_t BITS	   = Bits;
			static constexpr cpp::size_t WORD_SIZE = sizeof(WordType) * CHAR_BIT;

			static_assert(Bits > 0 && Bits % WORD_SIZE == 0, "Number of bits in BigInt should be a multiple of WORD_SIZE.");

			static constexpr cpp::size_t WORD_COUNT = Bits / WORD_SIZE;

			WordType val[WORD_COUNT]{}; // Defaults zero-initialized

			constexpr BigInt() = default;

			constexpr BigInt(const BigInt & other) = default;

			template <cpp::size_t OtherBits, bool OtherSigned, typename OtherWordType = WordType>
			constexpr BigInt(const BigInt<OtherBits, OtherSigned, OtherWordType> & other) // NOLINT(google-explicit-function Object() { [native code] })
			{
				using BigIntOther							   = BigInt<OtherBits, OtherSigned, OtherWordType>;
				[[maybe_unused]] const bool should_sign_extend = Signed && other.is_neg();

				static_assert(!(Bits == OtherBits && WORD_SIZE != BigIntOther::WORD_SIZE),
							  "Casting between BigInts with the same bit width but different word sizes is untested.");

				if constexpr (BigIntOther::WORD_SIZE < WORD_SIZE)
				{
					constexpr cpp::size_t WORD_SIZE_RATIO = WORD_SIZE / BigIntOther::WORD_SIZE;
					static_assert((WORD_SIZE % BigIntOther::WORD_SIZE) == 0, "Word types must be multiples of each other for correct conversion.");
					if constexpr (OtherBits >= Bits)
					{
						for (cpp::size_t i = 0; i < WORD_COUNT; ++i)
						{
							WordType cur_word = 0;

							for (cpp::size_t j = 0; j < WORD_SIZE_RATIO; ++j)
							{
								cur_word |= static_cast<WordType>(other[(i * WORD_SIZE_RATIO) + j]) << (BigIntOther::WORD_SIZE * j);
							}

							val[i] = cur_word;
						}
					}
					else
					{
						cpp::size_t i	  = 0;
						WordType cur_word = 0;

						for (; i < BigIntOther::WORD_COUNT; ++i)
						{
							cur_word |= static_cast<WordType>(other[i]) << (BigIntOther::WORD_SIZE * (i % WORD_SIZE_RATIO));
							if ((i % WORD_SIZE_RATIO) == WORD_SIZE_RATIO - 1)
							{
								val[i / WORD_SIZE_RATIO] = cur_word;
								cur_word				 = 0;
							}
						}

						const WordType extension_bits = should_sign_extend ? cpp::numeric_limits<WordType>::max() : cpp::numeric_limits<WordType>::min();
						if ((i % WORD_SIZE_RATIO) != 0)
						{
							cur_word |= static_cast<WordType>(extension_bits) << (BigIntOther::WORD_SIZE * (i % WORD_SIZE_RATIO));
						}

						val[i / WORD_SIZE_RATIO] = cur_word;
						extend((i / WORD_SIZE_RATIO) + 1, should_sign_extend);
					}
				}
				else if constexpr (BigIntOther::WORD_SIZE == WORD_SIZE)
				{
					if constexpr (OtherBits >= Bits)
					{
						for (cpp::size_t i = 0; i < WORD_COUNT; ++i)
						{
							val[i] = other[i];
						}
					}
					else
					{
						cpp::size_t i = 0;

						for (; i < BigIntOther::WORD_COUNT; ++i)
						{
							val[i] = other[i];
						}

						extend(i, should_sign_extend);
					}
				}
				else
				{
					constexpr cpp::size_t WORD_SIZE_RATIO = BigIntOther::WORD_SIZE / WORD_SIZE;
					static_assert((BigIntOther::WORD_SIZE % WORD_SIZE) == 0, "Word types must be multiples of each other for correct conversion.");
					if constexpr (OtherBits >= Bits)
					{
						for (cpp::size_t i = 0; i < WORD_COUNT; ++i)
						{
							val[i] = static_cast<WordType>(other[i / WORD_SIZE_RATIO] >> ((i % WORD_SIZE_RATIO) * WORD_SIZE));
						}
					}
					else
					{
						cpp::size_t i = 0;

						for (; i < BigIntOther::WORD_COUNT; ++i)
						{
							for (cpp::size_t j = 0; j < WORD_SIZE_RATIO; ++j)
							{
								val[(i * WORD_SIZE_RATIO) + j] = static_cast<WordType>(other[i] >> (j * WORD_SIZE));
							}
						}

						extend(i * WORD_SIZE_RATIO, should_sign_extend);
					}
				}
			}

			template <cpp::size_t N>
			// NOLINTNEXTLINE(*-explicit-function, *-explicit-constructor) - Cannot be marked explicit.
			constexpr BigInt(const WordType (&nums)[N]) // NOLINT(modernize-avoid-c-arrays, cppcoreguidelines-avoid-c-arrays, hicpp-avoid-c-arrays) - We are
														// intentionally using C-style arrays here.
			{
				static_assert(N == WORD_COUNT);

				for (cpp::size_t i = 0; i < WORD_COUNT; ++i)
				{
					val[i] = nums[i];
				}
			}

			template <typename T, typename = cpp::enable_if_t<support::traits::ccm_is_integral_v<T>>>
			// NOLINTNEXTLINE(*-explicit-function, *-explicit-constructor) - Cannot be marked explicit.
			constexpr BigInt(T v)
			{
				constexpr cpp::size_t T_SIZE = sizeof(T) * CHAR_BIT;
				bool is_neg					 = false;
				if constexpr (support::traits::ccm_is_signed_v<T>)
				{
					is_neg = v < 0;
				}

				for (cpp::size_t i = 0; i < WORD_COUNT; ++i)
				{
					if (v == 0)
					{
						extend(i, is_neg);
						return;
					}

					val[i] = static_cast<WordType>(v);
					if constexpr (T_SIZE > WORD_SIZE)
					{
						v >>= WORD_SIZE;
					}
					else
					{
						v = 0;
					}
				}
			}

			constexpr BigInt & operator=(const BigInt & other) = default;

			template <typename T>
			constexpr BigInt & operator=(T v)
			{
				*this = BigInt(v);
				return *this;
			}

			static constexpr BigInt zero()
			{
				return BigInt();
			}

			static constexpr BigInt one()
			{
				return BigInt(1);
			}

			static constexpr BigInt all_ones()
			{
				return ~zero();
			}

			static constexpr BigInt min()
			{
				BigInt out; // NOLINT(misc-const-correctness)
				if constexpr (SIGNED)
				{
					out.set_msb();
				}

				return out;
			}

			static constexpr BigInt max()
			{
				BigInt out = all_ones(); // NOLINT(misc-const-correctness)
				if constexpr (SIGNED)
				{
					out.clear_msb();
				}

				return out;
			}

			[[nodiscard]] constexpr bool is_neg() const
			{
				return SIGNED && get_msb();
			}

			template <cpp::size_t OtherBits, bool OtherSigned, typename OtherWordType>
			constexpr explicit operator BigInt<OtherBits, OtherSigned, OtherWordType>() const
			{
				return BigInt<OtherBits, OtherSigned, OtherWordType>(this);
			}

			template <typename T>
			constexpr explicit operator T() const
			{
				return to<T>();
			}

			// This function is only enabled for integral types excluding bool.
			template <typename T>
			constexpr cpp::enable_if_t<support::traits::ccm_is_integral_v<T> && !cpp::is_same_v<T, bool>, T> to() const
			{
				using Accumulator			 = support::traits::ccm_make_unsigned_t<decltype(+T{})>;
				constexpr cpp::size_t T_SIZE = sizeof(T) * CHAR_BIT;			 // Identify the size of the target type.
				auto lo						 = static_cast<Accumulator>(val[0]); // Initialize the result with the first word of the BigInt.

				// If the target size is less than or equal to the word size, return the initial value.
				if constexpr (T_SIZE <= WORD_SIZE)
				{
					return static_cast<T>(lo);
				}

				// Calculate the maximum number of words to process.
				constexpr cpp::size_t MAX_COUNT = T_SIZE > Bits ? WORD_COUNT : T_SIZE / WORD_SIZE;

				// Combine the words into the result, shifting each word to its proper position.
				for (cpp::size_t i = 1; i < MAX_COUNT; ++i)
				{
					lo |= static_cast<Accumulator>(val[i]) << (WORD_SIZE * i);
				}

				// If the BigInt is signed and the target size is greater than the BigInt size, sign-extend the result if the original value was negative.
				if constexpr (Signed && (T_SIZE > Bits))
				{
					constexpr Accumulator MASK = ~Accumulator{} << Bits;
					if (is_neg())
					{
						lo |= MASK;
					}
				}

				return static_cast<T>(lo);
			}

			constexpr explicit operator bool() const
			{
				return !is_zero();
			}

			constexpr bool is_zero() const
			{
				return simd::all_zero(val);
			}

			constexpr WordType add_overflow(const BigInt & rhs)
			{
				return multiword::add_with_carry(val, rhs.val);
			}

			constexpr BigInt operator+(const BigInt & other) const
			{
				BigInt result = *this;
				result.add_overflow(other);
				return result;
			}

			constexpr BigInt operator+(BigInt && other) const
			{
				other.add_overflow(*this); // We ignore the returned carry value here.
				return other;
			}

			constexpr BigInt & operator+=(const BigInt & other)
			{
				add_overflow(other); // We ignore the returned carry value here.
				return *this;
			}

			constexpr WordType sub_overflow(const BigInt & rhs)
			{
				return multiword::sub_with_borrow(val, rhs.val);
			}

			constexpr BigInt operator-(const BigInt & other) const
			{
				BigInt result = *this;
				result.sub_overflow(other); // We ignore the returned carry value here.
				return result;
			}

			constexpr BigInt & operator-=(const BigInt & other)
			{
				if (sub_overflow(other)) // Perform subtraction, and if the returned carry is true, we have an overflow.
				{
					// Attempt to set errno to ERANGE and raise FE_OVERFLOW if we are able to.
					support::fenv::report_error(ERANGE, CCM_FE_OVERFLOW);
				}

				return *this;
			}

			constexpr WordType mul(WordType x)
			{
				return multiword::scalar_multiply_with_carry(val, x);
			}

			template <cpp::size_t OtherBits>
			constexpr auto ful_mul(const BigInt<OtherBits, Signed, WordType> & other) const
			{
				BigInt<Bits + OtherBits, Signed, WordType> result;
				multiword::multiply_with_carry(result.val, val, other.val);
				return result;
			}

			constexpr BigInt operator*(const BigInt & other) const
			{
				return BigInt(ful_mul(other));
			}

			[[nodiscard]] constexpr BigInt quick_mul_hi(const BigInt & other) const
			{
				BigInt result;
				multiword::quick_mul_hi(result.val, val, other.val);
				return result;
			}

			// 0 ^ 0 is equal to 1.
			constexpr void pow_n(cpp::uint64_t expo)
			{
				static_assert(!Signed);
				BigInt result	 = one();
				BigInt cur_power = *this;

				while (expo > 0)
				{
					if ((expo % 2) > 0)
					{
						result *= cur_power;
					}

					expo >>= 1;
					cur_power *= cur_power;
				}

				*this = result;
			}

			constexpr Optional<BigInt> div(const BigInt & divider)
			{
				if (CCM_UNLIKELY(divider.is_zero()))
				{
					return {};
				}

				if (CCM_UNLIKELY(divider == BigInt::one()))
				{
					return BigInt::zero();
				}

				Division result;
				if constexpr (SIGNED)
				{
					result = divide_signed(*this, divider);
				}
				else
				{
					const auto unsigned_result = divide_unsigned(*this, divider);
					result.quotient			   = BigInt(unsigned_result.quotient);
					result.remainder		   = BigInt(unsigned_result.remainder);
				}

				*this = result.quotient;
				return result.remainder;
			}

			constexpr Optional<BigInt> div_uint_half_times_pow_2(multiword::half_width_t<WordType> x, cpp::size_t e)
			{
				BigInt remainder;
				if (x == 0)
				{
					return {};
				}

				if (e >= Bits)
				{
					remainder = *this;
					*this	  = BigInt<Bits, false, WordType>();
					return remainder;
				}

				BigInt quotient;
				auto x_word							 = static_cast<WordType>(x);
				constexpr cpp::size_t LOG2_WORD_SIZE = support::bit_width(WORD_SIZE) - 1;
				constexpr cpp::size_t HALF_WORD_SIZE = WORD_SIZE >> 1;
				constexpr WordType HALF_MASK		 = ((WordType(1) << HALF_WORD_SIZE) - 1);

				// "lower" is equal to the smallest multiple of WORD_SIZE that is >= e.
				cpp::size_t lower = ((e >> LOG2_WORD_SIZE) + static_cast<cpp::size_t>((e & (WORD_SIZE - 1)) != 0)) << LOG2_WORD_SIZE;

				// "lower_pos" is the index of the closest WORD_SIZE bit chunk >= 2^e.
				cpp::size_t lower_pos = lower / WORD_SIZE;

				WordType rem = 0; // Track the current remainder of mod x * 2^(32*i)

				// pos represents the current index of the current 64-bit chunk that we are currently processing.
				cpp::size_t pos = WORD_COUNT;

				// Process each WORD_SIZE-bit chunk.
				for (cpp::size_t q_pos = WORD_COUNT - lower_pos; q_pos > 0; --q_pos)
				{
					// q_pos is the index of the current WORD_SIZE-bit chunk of the quotient being processed, plus 1.
					// Perform division and modulus with the divisor:
					//   x * 2^(WORD_SIZE * q_pos - WORD_SIZE / 2),
					// This uses the upper half (WORD_SIZE / 2) bits of the current WORD_SIZE-bit chunk.
					rem <<= HALF_WORD_SIZE;
					rem += val[--pos] >> HALF_WORD_SIZE;
					WordType q_tmp = rem / x_word;
					rem %= x_word;

					/// Perform division and modulus with the divisor:
					//   x * 2^(WORD_SIZE * (q_pos - 1)),
					// This uses the lower half (WORD_SIZE / 2) bits of the current WORD_SIZE-bit chunk.
					rem <<= HALF_WORD_SIZE;
					rem += val[pos] & HALF_MASK;
					quotient.val[q_pos - 1] = (q_tmp << HALF_WORD_SIZE) + (rem / x_word);
					rem %= x_word;
				}

				// At this point, we have:
				//   quotient = y / (x * 2^lower)
				//   rem = (y % (x * 2^lower)) / 2^lower
				// If lower > e, we need to adjust the quotient and remainder:
				//   y / (x * 2^e) = [ y / (x * 2^lower) ] * 2^(lower - e) + (rem * 2^(lower - e)) / x
				//   (y % (x * 2^e)) / 2^e = (rem * 2^(lower - e)) % x
				if (cpp::size_t last_shift = lower - e; last_shift > 0)
				{
					quotient <<= last_shift;
					WordType q_tmp = 0;
					WordType d	   = val[--pos];
					if (last_shift >= HALF_WORD_SIZE)
					{
						// When performing the shifting of (rem * 2^(lower - e)), we might overflow our word type.
						// Due to this, we perform a half-word shift to avoid overflow.
						rem <<= HALF_WORD_SIZE;
						rem += d >> HALF_WORD_SIZE;
						d &= HALF_MASK;
						q_tmp = rem / x_word;
						rem %= x_word;
						last_shift -= HALF_WORD_SIZE;
					}
					else
					{
						// Use the upper half-word of the current chunk only.
						d >>= HALF_WORD_SIZE;
					}

					if (last_shift > 0)
					{
						rem <<= HALF_WORD_SIZE;
						rem += d;
						q_tmp <<= last_shift;
						x_word <<= HALF_WORD_SIZE - last_shift;
						q_tmp += rem / x_word;
						rem %= x_word;
					}

					quotient.val[0] += q_tmp;

					if (lower - e <= HALF_WORD_SIZE)
					{
						// IF we have the remainder rem * 2^(lower - e), it might overflow to a higher word type chunk.
						// Due to this, we will adjust the remainder to defend against overflow.
						if (pos < WORD_COUNT - 1)
						{
							remainder[pos + 1] = rem >> HALF_WORD_SIZE;
						}

						remainder[pos] = (rem << HALF_WORD_SIZE) + (val[pos] & HALF_MASK);
					}
					else
					{
						remainder[pos] = rem;
					}
				}
				else
				{
					remainder[pos] = rem;
				}

				// Set the remaining lower bits of the remainder.
				for (; pos > 0; --pos)
				{
					remainder[pos - 1] = val[pos - 1];
				}

				*this = quotient;
				return remainder;
			}

			constexpr BigInt operator/(const BigInt & other) const
			{
				BigInt result(*this);
				result.div(other);
				return result;
			}

			constexpr BigInt & operator/=(const BigInt & other)
			{
				div(other);
				return *this;
			}

			constexpr BigInt operator%(const BigInt & other) const
			{
				BigInt result(*this);
				return *result.div(other);
			}

			constexpr BigInt & operator%=(const BigInt & other)
			{
				*this = *this % other;
				return *this;
			}

			constexpr BigInt & operator*=(const BigInt & other)
			{
				*this = *this * other;
				return *this;
			}

			template <typename T>
			constexpr BigInt & operator<<=(T s)
			{
				multiword::shift<multiword::Direction::eLeft, SIGNED>(val, static_cast<cpp::size_t>(s));
				return *this;
			}

			template <typename T>
			constexpr BigInt operator<<(T s) const
			{
				BigInt shifted = *this;
				shifted <<= s;
				return shifted;
			}

			template <typename T>
			constexpr BigInt & operator>>=(T s)
			{
				multiword::shift<multiword::Direction::eRight, SIGNED>(val, static_cast<cpp::size_t>(s));
				return *this;
			}

			template <typename T>
			constexpr BigInt operator>>(T s) const
			{
				BigInt shifted = *this;
				shifted >>= s;
				return shifted;
			}

#define DEFINE_BINOP(OP)                                                                                                                                       \
	friend constexpr BigInt & operator OP## = (BigInt & lhs, const BigInt & rhs)                                                                               \
	{                                                                                                                                                          \
		for (cpp::size_t i = 0; i < WORD_COUNT; ++i)                                                                                                           \
		{                                                                                                                                                      \
			lhs[i] OP## = rhs[i];                                                                                                                              \
		}                                                                                                                                                      \
		return lhs;                                                                                                                                            \
	}                                                                                                                                                          \
	friend constexpr BigInt operator OP(BigInt lhs, const BigInt & rhs)                                                                                        \
	{                                                                                                                                                          \
		lhs OP## = rhs;                                                                                                                                        \
		return lhs;                                                                                                                                            \
	}

			DEFINE_BINOP(&) // Defines the bitwise operator & and &=.
			DEFINE_BINOP(|) // Defines the bitwise operator | and |=.
			DEFINE_BINOP(^) // Defines the bitwise operator ^ and ^=.
#undef DEFINE_BINOP

			constexpr BigInt operator~() const
			{
				BigInt result;

				for (cpp::size_t i = 0; i < WORD_COUNT; ++i)
				{
					result[i] = ~val[i];
				}

				return result;
			}

			constexpr BigInt operator-() const
			{
				BigInt result(*this);
				result.negate();
				return result;
			}

			friend constexpr bool operator==(const BigInt & lhs, const BigInt & rhs)
			{
				for (cpp::size_t i = 0; i < WORD_COUNT; ++i)
				{
					if (lhs.val[i] != rhs.val[i])
					{
						return false;
					}
				}

				return true;
			}

			friend constexpr bool operator!=(const BigInt & lhs, const BigInt & rhs)
			{
				return !(lhs == rhs);
			}

			friend constexpr bool operator>(const BigInt & lhs, const BigInt & rhs)
			{
				return cmp(lhs, rhs) > 0;
			}

			friend constexpr bool operator>=(const BigInt & lhs, const BigInt & rhs)
			{
				return cmp(lhs, rhs) >= 0;
			}

			friend constexpr bool operator<(const BigInt & lhs, const BigInt & rhs)
			{
				return cmp(lhs, rhs) < 0;
			}

			friend constexpr bool operator<=(const BigInt & lhs, const BigInt & rhs)
			{
				return cmp(lhs, rhs) <= 0;
			}

			constexpr BigInt & operator++()
			{
				increment();
				return *this;
			}

			constexpr BigInt operator++(int) // NOLINT(cert-dcl21-cpp)
			{
				BigInt old_val(*this);
				increment();
				return old_val;
			}

			constexpr BigInt & operator--()
			{
				decrement();
				return *this;
			}

			constexpr BigInt operator--(int) // NOLINT(cert-dcl21-cpp)
			{
				BigInt old_val(*this);
				decrement();
				return old_val;
			}

			constexpr const WordType & operator[](cpp::size_t i) const
			{
				return val[i];
			}

			constexpr WordType & operator[](cpp::size_t i)
			{
				return val[i];
			}

			[[nodiscard]] constexpr bool get_bit(cpp::size_t i) const
			{
				const cpp::size_t word_index = i / WORD_SIZE;
				return (WordType(1) & (val[word_index] >> (i % WORD_SIZE))) != 0;
			}

			constexpr void set_bit(cpp::size_t i)
			{
				const cpp::size_t word_index = i / WORD_SIZE;
				val[word_index] |= WordType(1) << (i % WORD_SIZE);
			}

		private:
			friend constexpr int cmp(const BigInt & lhs, const BigInt & rhs)
			{
				constexpr auto compare = [](WordType a, WordType b)
				{
					if (a > b)
					{
						return a == b ? 0 : 1;
					}

					return a == b ? 0 : -1;
				};

				if constexpr (Signed)
				{
					const bool lhs_is_neg = lhs.is_neg();
					if (const bool rhs_is_neg = rhs.is_neg(); lhs_is_neg != rhs_is_neg)
					{
						return rhs_is_neg ? 1 : -1;
					}
				}

				for (cpp::size_t i = WORD_COUNT; i-- > 0;)
				{
					if (auto cmp = compare(lhs[i], rhs[i]); cmp != 0)
					{
						return cmp;
					}
				}

				return 0;
			}

			constexpr void bitwise_not()
			{
				for (auto & part : val)
				{
					part = ~part;
				}
			}

			constexpr void negate()
			{
				bitwise_not();
				increment();
			}

			constexpr void increment()
			{
				constexpr WordType one[] = {1};
				multiword::add_with_carry(val, one);
			}

			constexpr void decrement()
			{
				constexpr WordType one[] = {1};
				multiword::sub_with_borrow(val, one);
			}

			constexpr void extend(cpp::size_t index, bool is_neg)
			{
				const WordType value = is_neg ? cpp::numeric_limits<WordType>::max() : cpp::numeric_limits<WordType>::min();

				for (cpp::size_t i = index; i < WORD_COUNT; ++i)
				{
					val[i] = value;
				}
			}

			[[nodiscard]] constexpr bool get_msb() const
			{
				return val[WORD_COUNT - 1] >> (WORD_SIZE - 1);
			}

			constexpr void set_msb()
			{
				val[WORD_COUNT - 1] |= support::mask_leading_ones<WordType, 1>();
			}

			constexpr void clear_msb()
			{
				val[WORD_COUNT - 1] &= support::mask_trailing_ones<WordType, WORD_SIZE - 1>();
			}

			constexpr static UnsignedDivision divide_unsigned(const unsigned_type & dividend, const unsigned_type & divider)
			{
				unsigned_type remainder = dividend;
				unsigned_type quotient;
				if (remainder >= divider)
				{
					unsigned_type subtractor = divider;
					int cur_bit				 = multiword::countl_zero(subtractor.val) - multiword::countl_zero(remainder.val);
					subtractor <<= static_cast<cpp::size_t>(cur_bit);

					while (cur_bit >= 0 && remainder > 0)
					{
						if (remainder >= subtractor)
						{
							remainder -= subtractor;
							quotient.set_bit(static_cast<cpp::size_t>(cur_bit));
						}

						--cur_bit;
						subtractor >>= 1;
					}
				}

				return UnsignedDivision{quotient, remainder};
			}

			constexpr static Division divide_signed(const BigInt & dividend, const BigInt & divider)
			{
				// This is a special case for the minimum value, as it is not possible to negate the minimum value of a signed integer.
				if (dividend == min() && divider == min())
				{
					return Division{one(), zero()};
				}

				// Convert the dividend and divider to unsigned values.
				unsigned_type udividend(dividend);
				unsigned_type udivider(divider);

				// If the dividend is negative, negate it.
				const bool dividend_is_neg = dividend.is_neg();
				const bool divider_is_neg  = divider.is_neg();
				if (dividend_is_neg)
				{
					udividend.negate();
				}

				if (divider_is_neg)
				{
					udivider.negate();
				}

				// Use the unsigned division function to calculate the quotient and remainder.
				const auto unsigned_result = divide_unsigned(udividend, udivider);

				// Convert the unsigned quotient and remainder back to signed values.
				Division result;
				result.quotient	 = signed_type(unsigned_result.quotient);
				result.remainder = signed_type(unsigned_result.remainder);

				// If the dividend and divisor have different signs, negate the quotient.
				if (dividend_is_neg != divider_is_neg)
				{
					result.quotient.negate();
				}

				// If the dividend was negative, negate the remainder.
				if (dividend_is_neg)
				{
					result.remainder.negate();
				}

				return result;
			}

			friend signed_type;
			friend unsigned_type;
		};

		template <cpp::size_t Bits, bool Signed, typename WordType, typename T>
		constexpr bool operator==(const BigInt<Bits, Signed, WordType> & lhs, T rhs)
		{
			return lhs == static_cast<BigInt<Bits, Signed, WordType>>(rhs);
		}

		namespace internal
		{

			template <cpp::size_t Bits>
			struct WordTypeSelector : support::traits::type_identity<
#ifdef CCM_TYPES_HAS_INT64
										  cpp::uint64_t
#else
										  cpp::uint32_t
#endif
										  >
			{};

			// In special cases where a size of 16 bits is requested, we use a 16-bit word type instead.
			template <>
			struct WordTypeSelector<16> : support::traits::type_identity<cpp::uint16_t>
			{};

			// In special cases where a size of 32 or 96 bits is requested, we use a 32-bit word type instead.
			template <>
			struct WordTypeSelector<32> : support::traits::type_identity<cpp::uint32_t>
			{};

			template <>
			struct WordTypeSelector<96> : support::traits::type_identity<cpp::uint32_t>
			{};

			template <cpp::size_t Bits>
			using WordTypeSelectorT = typename WordTypeSelector<Bits>::type;
		} // namespace internal

		template <cpp::size_t Bits>
		using UInt = BigInt<Bits, false, internal::WordTypeSelectorT<Bits>>;

		template <cpp::size_t Bits>
		using Int = BigInt<Bits, true, internal::WordTypeSelectorT<Bits>>;
	} // namespace types

CCM_END_INTERNAL_NAMESPACE

/// \endcond

/// Specialization of std::numeric_limits for BigInt types.
namespace std
{

	template <ccm::_internal::cpp::size_t Bits, bool Signed, typename WordType>
	// ReSharper disable once CppMismatchedClassTags - Compilers are inconsistent with struct or class. Functionally the selection does not matter.
	struct numeric_limits<ccm::_internal::types::BigInt<Bits, Signed, WordType>>
	{
	public:
		static constexpr ccm::_internal::types::BigInt<Bits, Signed, WordType> max()
		{
			return ccm::_internal::types::BigInt<Bits, Signed, WordType>::max();
		}

		static constexpr ccm::_internal::types::BigInt<Bits, Signed, WordType> min()
		{
			return ccm::_internal::types::BigInt<Bits, Signed, WordType>::min();
		}

		static constexpr int digits = static_cast<int>(Bits - static_cast<ccm::_internal::cpp::size_t>(Signed));
	};

} // namespace std

/// Special helper type traits for BigInt types.
/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace types
	{
		template <typename T>
		struct is_big_int : support::traits::false_type
		{};

		template <cpp::size_t Bits, bool Signed, typename T>
		struct is_big_int<BigInt<Bits, Signed, T>> : support::traits::true_type
		{};

		template <class T>
		constexpr bool is_big_int_v = is_big_int<T>::value;

		template <typename T>
		struct is_integral_or_big_int : support::traits::bool_constant<(support::traits::ccm_is_integral_v<T> || is_big_int_v<T>)>
		{};

		template <typename T>
		constexpr bool is_integral_or_big_int_v = is_integral_or_big_int<T>::value;

		template <typename T>
		struct make_big_int_unsigned;

		template <cpp::size_t Bits, bool Signed, typename T>
		struct make_big_int_unsigned<BigInt<Bits, Signed, T>> : support::traits::type_identity<BigInt<Bits, false, T>>
		{};

		template <typename T>
		using make_big_int_unsigned_t = typename make_big_int_unsigned<T>::type;

		template <typename T>
		struct make_big_int_signed;

		template <cpp::size_t Bits, bool Signed, typename T>
		struct make_big_int_signed<BigInt<Bits, Signed, T>> : support::traits::type_identity<BigInt<Bits, true, T>>
		{};

		template <typename T>
		using make_big_int_signed_t = typename make_big_int_signed<T>::type;

		template <typename T, class = void>
		struct make_integral_or_big_int_unsigned;

		template <typename T>
		struct make_integral_or_big_int_unsigned<T, cpp::enable_if_t<support::traits::ccm_is_integral_v<T>>> : support::traits::ccm_make_unsigned<T>
		{};

		template <typename T>
		struct make_integral_or_big_int_unsigned<T, cpp::enable_if_t<is_big_int_v<T>>> : make_big_int_unsigned<T>
		{};

		template <typename T>
		using make_integral_or_big_int_unsigned_t = typename make_integral_or_big_int_unsigned<T>::type;

		template <typename T, class = void>
		struct make_integral_or_big_int_signed;

		template <typename T>
		struct make_integral_or_big_int_signed<T, cpp::enable_if_t<support::traits::ccm_is_integral_v<T>>> : support::traits::ccm_make_signed<T>
		{};

		template <typename T>
		struct make_integral_or_big_int_signed<T, cpp::enable_if_t<is_big_int_v<T>>> : make_big_int_signed<T>
		{};

		template <typename T>
		using make_integral_or_big_int_signed_t = typename make_integral_or_big_int_signed<T>::type;
	} // namespace types

CCM_END_INTERNAL_NAMESPACE

/// \endcond

/// Specialization of the bits.hpp header for BigInt types.
/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace support
	{
		template <typename T>
		[[nodiscard]] constexpr cpp::enable_if_t<types::is_big_int_v<T>, int> popcount(T value)
		{
			int bits = 0;

			for (auto word : value.val)
			{
				if (word)
				{
					bits += popcount(word);
				}
			}

			return bits;
		}

		template <typename T>
		[[nodiscard]] constexpr cpp::enable_if_t<types::is_big_int_v<T>, bool> has_single_bit(T value)
		{
			int bits = 0;

			for (auto word : value.val)
			{
				if (word == 0)
				{
					continue;
				}

				bits += popcount(word);
				if (bits > 1)
				{
					return false;
				}
			}

			return bits == 1;
		}

		template <typename T>
		[[nodiscard]] constexpr cpp::enable_if_t<types::is_big_int_v<T>, int> countr_zero(const T & value)
		{
			return types::multiword::count_bits<types::multiword::Direction::eRight>(value.val, support::countr_zero);
		}

		template <typename T>
		[[nodiscard]] constexpr cpp::enable_if_t<types::is_big_int_v<T>, int> countl_zero(const T & value)
		{
			return types::multiword::countl_zero(value.val);
		}

		template <typename T>
		[[nodiscard]] constexpr cpp::enable_if_t<types::is_big_int_v<T>, int> countl_one(const T & value)
		{
			return types::multiword::count_bits<types::multiword::Direction::eLeft>(value.val, support::countl_one);
		}

		template <typename T>
		[[nodiscard]] constexpr cpp::enable_if_t<types::is_big_int_v<T>, int> countr_one(const T & value)
		{
			return types::multiword::count_bits<types::multiword::Direction::eRight>(value.val, support::countr_one);
		}

		template <typename T>
		[[nodiscard]] constexpr cpp::enable_if_t<types::is_big_int_v<T>, int> bit_width(T value)
		{
			return cpp::numeric_limits<T>::digits - countl_zero(value);
		}

		template <typename T>
		[[nodiscard]] constexpr cpp::enable_if_t<types::is_big_int_v<T>, T> rotl(T value, int rotate)
		{
			constexpr int width = static_cast<int>(T::BITS);
			const int offset	= rotate % width;
			if (offset == 0)
			{
				return value;
			}

			const int left	= offset > 0 ? offset : width + offset;
			const auto bits = static_cast<typename T::unsigned_type>(value);
			return static_cast<T>((bits << left) | (bits >> (width - left)));
		}

		template <typename T>
		[[nodiscard]] constexpr cpp::enable_if_t<types::is_big_int_v<T>, T> rotr(T value, int rotate)
		{
			return rotl(value, -(rotate % static_cast<int>(T::BITS)));
		}

		template <typename T, cpp::size_t count>
		constexpr cpp::enable_if_t<types::is_big_int_v<T>, T> mask_trailing_ones()
		{
			static_assert(!T::SIGNED && count <= T::BITS);
			if constexpr (count == T::BITS)
			{
				return T::all_ones();
			}

			constexpr cpp::size_t QUOTIENT	= count / T::WORD_SIZE;
			constexpr cpp::size_t REMAINDER = count % T::WORD_SIZE;
			constexpr auto ALL_ONES_WORD	= cpp::numeric_limits<typename T::word_type>::max();
			T out; // zero initialized

			for (cpp::size_t i = 0; i <= QUOTIENT; ++i)
			{
				out[i] = i < QUOTIENT ? ALL_ONES_WORD : mask_trailing_ones<typename T::word_type, REMAINDER>();
			}

			return out;
		}

		template <typename T, cpp::size_t count>
		constexpr cpp::enable_if_t<types::is_big_int_v<T>, T> mask_leading_ones()
		{
			static_assert(!T::SIGNED && count <= T::BITS);
			if constexpr (count == T::BITS)
			{
				return T::all_ones();
			}

			constexpr cpp::size_t QUOTIENT	= (T::BITS - count - 1U) / T::WORD_SIZE;
			constexpr cpp::size_t REMAINDER = count % T::WORD_SIZE;
			constexpr auto ALL_ONES_WORD	= cpp::numeric_limits<typename T::word_type>::max();
			T out; // zero initialized

			for (cpp::size_t i = QUOTIENT; i < T::WORD_COUNT; ++i)
			{
				out[i] = i > QUOTIENT ? ALL_ONES_WORD : mask_leading_ones<typename T::word_type, REMAINDER>();
			}

			return out;
		}

		template <typename T, cpp::size_t count>
		constexpr cpp::enable_if_t<types::is_big_int_v<T>, T> mask_trailing_zeros()
		{
			return mask_leading_ones<T, T::BITS - count>();
		}

		template <typename T, cpp::size_t count>
		constexpr cpp::enable_if_t<types::is_big_int_v<T>, T> mask_leading_zeros()
		{
			return mask_trailing_ones<T, T::BITS - count>();
		}

		template <typename T>
		[[nodiscard]] constexpr cpp::enable_if_t<types::is_big_int_v<T>, int> count_zeros(T value)
		{
			return popcount(~value);
		}

		template <typename T>
		[[nodiscard]] constexpr cpp::enable_if_t<types::is_big_int_v<T>, int> first_leading_zero(T value)
		{
			return value == T::all_ones() ? 0 : countl_one(value) + 1;
		}

		template <typename T>
		[[nodiscard]] constexpr cpp::enable_if_t<types::is_big_int_v<T>, int> first_leading_one(T value)
		{
			return first_leading_zero(~value);
		}

		template <typename T>
		[[nodiscard]] constexpr cpp::enable_if_t<types::is_big_int_v<T>, int> first_trailing_zero(T value)
		{
			return value == T::all_ones() ? 0 : countr_zero(~value) + 1;
		}

		template <typename T>
		[[nodiscard]] constexpr cpp::enable_if_t<types::is_big_int_v<T>, int> first_trailing_one(T value)
		{
			return value.is_zero() ? 0 : countr_zero(value) + 1;
		}
	} // namespace support

CCM_END_INTERNAL_NAMESPACE

/// \endcond

#if defined(_MSC_VER) && !defined(__clang__)
CCM_RESTORE_MSVC_WARNING()
#endif

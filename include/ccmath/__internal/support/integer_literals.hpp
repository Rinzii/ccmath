/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

// Adapted from LLVM for portability. https://github.com/llvm/llvm-project/

#pragma once

#include "../config/abi.hpp"
#include "../cpp/cstdint.hpp"
#include "../predef/compiler_suppression/msvc_compiler_suppression.hpp"
#include "../types/big_int.hpp"
#include "../types/int128_types.hpp"
#include "unreachable.hpp"

#include <climits>

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace support
	{
		constexpr cpp::uint8_t operator""_u8(unsigned long long value)
		{
			return static_cast<cpp::uint8_t>(value);
		}

		constexpr cpp::uint16_t operator""_u16(unsigned long long value)
		{
			return static_cast<cpp::uint16_t>(value);
		}

		constexpr cpp::uint32_t operator""_u32(unsigned long long value)
		{
			return static_cast<cpp::uint32_t>(value);
		}

		constexpr cpp::uint64_t operator""_u64(unsigned long long value)
		{
			return static_cast<cpp::uint64_t>(value);
		}

		namespace internal
		{

			// Creates a T by reading digits from an array.
			template <typename T>
			constexpr T accumulate(int base, const cpp::uint8_t * digits, cpp::size_t size)
			{
				T value{};

				for (cpp::size_t i = 0; i < size; ++i)
				{
					value *= static_cast<T>(base);
					value += digits[i]; // NOLINT(cppcoreguidelines-pro-bounds-pointer-arithmetic)
				}

				return value;
			}

			// A static buffer to hold the digits for a T.
			template <typename T, int base>
			struct DigitBuffer
			{
				static_assert(base == 2 || base == 10 || base == 16);

				// Round log2(base) down to reserve enough space for decimal digits.
				static constexpr cpp::size_t calculate_bits_per_digit()
				{
					if constexpr (base == 2)
					{
						return 1;
					}

					if constexpr (base == 10)
					{
						return 3;
					}

					if constexpr (base == 16)
					{
						return 4;
					}

					return 0;
				}

				static constexpr cpp::size_t BITS_PER_DIGIT = calculate_bits_per_digit();
				static constexpr cpp::size_t MAX_DIGITS		= sizeof(T) * CHAR_BIT / BITS_PER_DIGIT;
				static constexpr cpp::uint8_t INVALID_DIGIT = 255;

				cpp::uint8_t digits[MAX_DIGITS]{};
				cpp::size_t size = 0;

				constexpr explicit DigitBuffer(const char * str, cpp::size_t length)
				{
					for (cpp::size_t index = 0; index < length; ++index)
					{
						push(str[index]);
					}
				}

				CCM_DISABLE_MSVC_WARNING(4127) // MSVC treats is_alpha as a constant expression. It is not.

				// The caller checks the decoded digit against the base.
				static constexpr cpp::uint8_t get_digit_value(const char c)
				{
					const auto to_lower = [](char ch)
					{
						return static_cast<char>(static_cast<unsigned char>(ch) | 32U);
					};

					const auto is_digit = [](char ch)
					{
						return ch >= '0' && ch <= '9';
					};

					const auto is_alpha = [](char ch)
					{
						return ('a' <= ch && ch <= 'z') || ('A' <= ch && ch <= 'Z');
					};

					if (is_digit(c))
					{
						return static_cast<cpp::uint8_t>(c - '0');
					}

					if (base > 10 && is_alpha(c))
					{
						return static_cast<cpp::uint8_t>(to_lower(c) - 'a' + 10);
					}

					return INVALID_DIGIT;
				}

				CCM_RESTORE_MSVC_WARNING()

				// Adds a single character to this buffer.
				constexpr void push(char c)
				{
					if (c == '\'')
					{
						return; // The character ' is valid but not taken into account.
					}

					const cpp::uint8_t value = get_digit_value(c);
					if (value >= base || size >= MAX_DIGITS)
					{
						// An unreachable call rejects invalid literals during constant evaluation, even in release builds.
						_internal::support::unreachable(); // invalid or too many characters.
					}

					digits[size] = value;
					++size;
				}
			};

			template <typename T>
			struct Parser
			{
				template <int base>
				static constexpr T parse(const char * str, cpp::size_t length)
				{
					const DigitBuffer<T, base> buffer(str, length);
					return accumulate<T>(base, buffer.digits, buffer.size);
				}
			};

			// Binary and hexadecimal digits pack directly into words. Decimal digits need multiword arithmetic.
			template <cpp::size_t N>
			struct Parser<types::UInt<N>>
			{
				using UIntT = types::UInt<N>;

				template <int base>
				static constexpr UIntT parse(const char * str, cpp::size_t length)
				{
					const DigitBuffer<UIntT, base> buffer(str, length);
					if constexpr (base == 10)
					{
						// Slow path, we sum and multiply BigInt for each digit.
						return accumulate<UIntT>(base, buffer.digits, buffer.size);
					}
					else
					{
						// Fill the least significant word first.
						using WordType = typename UIntT::word_type;
						UIntT value{};
						cpp::size_t size	= buffer.size;
						const auto & digits = buffer.digits;

						for (cpp::size_t i = 0; i < UIntT::WORD_COUNT; ++i)
						{
							constexpr cpp::size_t DIGITS = DigitBuffer<WordType, base>::MAX_DIGITS;
							const cpp::size_t chunk		 = size > DIGITS ? DIGITS : size;
							cpp::size_t const start		 = size - chunk;
							value[i]					 = accumulate<WordType>(base, &digits[start], chunk);
							size -= chunk;
						}

						return value;
					}
				}
			};

			// Detects the base of the number and dispatches to the right implementation.
			template <typename T>
			constexpr T parse_with_prefix_internal(const char * view, cpp::size_t length)
			{
				using P = Parser<T>;

				if (length >= 2 && view[0] == '0' && (view[1] == 'b' || view[1] == 'B'))
				{
					return P::template parse<2>(view + 2, length - 2);
				}

				if (length >= 2 && view[0] == '0' && (view[1] == 'x' || view[1] == 'X'))
				{
					return P::template parse<16>(view + 2, length - 2);
				}

				return P::template parse<10>(view, length);
			}

			constexpr cpp::size_t literal_length(const char * ptr)
			{
				cpp::size_t length = 0;

				while (ptr[length] != '\0')
				{
					++length;
				}

				return length;
			}

			template <typename T>
			constexpr T parse_with_prefix(const char * ptr)
			{
				if (ptr == nullptr)
				{
					return T();
				}

				return parse_with_prefix_internal<T>(ptr, literal_length(ptr));
			}

		} // namespace internal

		constexpr types::UInt<96> operator""_u96(const char * x)
		{
			return internal::parse_with_prefix<types::UInt<96>>(x);
		}

		constexpr types::uint128_t operator""_u128(const char * x)
		{
			return internal::parse_with_prefix<types::uint128_t>(x);
		}

		constexpr auto operator""_u256(const char * x)
		{
			return internal::parse_with_prefix<types::UInt<256>>(x);
		}

		template <typename T>
		constexpr T parse_bigint_internal(const char * view, cpp::size_t length)
		{
			if (length != 0 && (view[0] == '-' || view[0] == '+'))
			{
				auto positive = internal::parse_with_prefix_internal<T>(view + 1, length - 1);
				return view[0] == '-' ? -positive : positive;
			}

			return internal::parse_with_prefix_internal<T>(view, length);
		}

		template <typename T>
		constexpr T parse_bigint(const char * ptr)
		{
			if (ptr == nullptr)
			{
				return T();
			}

			return parse_bigint_internal<T>(ptr, internal::literal_length(ptr));
		}
	} // namespace support

CCM_END_INTERNAL_NAMESPACE

/// \endcond

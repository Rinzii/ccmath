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

#include "../predef/compiler_suppression/msvc_compiler_suppression.hpp"
#include "../types/big_int.hpp"
#include "../types/int128_types.hpp"
#include "unreachable.hpp"

#include <climits>
#include <cstddef>
#include <cstdint> // IWYU pragma: keep

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::support
{

	constexpr std::uint8_t operator""_u8(unsigned long long value)
	{
		return static_cast<std::uint8_t>(value);
	}

	constexpr std::uint16_t operator""_u16(unsigned long long value)
	{
		return static_cast<std::uint16_t>(value);
	}

	constexpr std::uint32_t operator""_u32(unsigned long long value)
	{
		return static_cast<std::uint32_t>(value);
	}

	constexpr std::uint64_t operator""_u64(unsigned long long value)
	{
		return static_cast<std::uint64_t>(value);
	}

	namespace internal
	{

		// Creates a T by reading digits from an array.
		template <typename T>
		constexpr T accumulate(int base, const std::uint8_t * digits, size_t size)
		{
			T value{};
			for (size_t i = 0; i < size; ++i)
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

			// One character provides log2(base) bits.
			// Base 2 and 16 provide exactly one and four bits per character respectively.
			// For base 10, a character provides log2(10) ≈ 3.32... which we round to 3
			// for buffer allocation.
			static constexpr std::size_t calculate_bits_per_digit()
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

			static constexpr std::size_t BITS_PER_DIGIT = calculate_bits_per_digit();
			static constexpr std::size_t MAX_DIGITS		= sizeof(T) * CHAR_BIT / BITS_PER_DIGIT;
			static constexpr std::uint8_t INVALID_DIGIT = 255;

			std::uint8_t digits[MAX_DIGITS]{};
			std::size_t size = 0;

			constexpr explicit DigitBuffer(const char * str, std::size_t length)
			{
				for (std::size_t index = 0; index < length; ++index)
				{
					push(str[index]);
				}
			}

			CCM_DISABLE_MSVC_WARNING(4127) // MSVC treats is_alpha as a constant expression. It is not.

			// Returns the digit for a particular character.
			// Returns INVALID_DIGIT if the character is invalid.
			static constexpr std::uint8_t get_digit_value(const char c)
			{
				const auto to_lower = [](char ch)
				{
					return static_cast<char>(std::byte(ch) | std::byte(32));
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
					return static_cast<std::uint8_t>(c - '0');
				}

				if (base > 10 && is_alpha(c))
				{
					return static_cast<std::uint8_t>(to_lower(c) - 'a' + 10);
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

				const std::uint8_t value = get_digit_value(c);
				if (value >= base || size >= MAX_DIGITS)
				{
					// During constant evaluation ccm::_internal::support::unreachable() will halt the
					// compiler as it is not executable. This is preferable over assert that
					// will only trigger in debug mode. Also, we cannot use static_assert
					// because value and size are not constant.
					_internal::support::unreachable(); // invalid or too many characters.
				}

				digits[size] = value;
				++size;
			}
		};

		// Generic implementation for native types (including __uint128_t or ExtInt
		// where available).
		template <typename T>
		struct Parser
		{
			template <int base>
			static constexpr T parse(const char * str, std::size_t length)
			{
				const DigitBuffer<T, base> buffer(str, length);
				return accumulate<T>(base, buffer.digits, buffer.size);
			}
		};

		// Specialization for UInt<N>.
		// Because this code runs at compile time, we try to make it efficient. For
		// binary and hexadecimal formats, we read digits by chunks of 64 bits and
		// produce the Big Int internal representation directly. For decimal numbers, we
		// go the slow path and use slower Big Int arithmetic.
		template <size_t N>
		struct Parser<types::UInt<N>>
		{
			using UIntT = types::UInt<N>;

			template <int base>
			static constexpr UIntT parse(const char * str, std::size_t length)
			{
				const DigitBuffer<UIntT, base> buffer(str, length);
				if constexpr (base == 10)
				{
					// Slow path, we sum and multiply BigInt for each digit.
					return accumulate<UIntT>(base, buffer.digits, buffer.size);
				}
				else
				{
					// Fast path, we consume blocks of WordType and create the BigInt's
					// internal representation directly.
					using WordType = typename UIntT::word_type;
					UIntT value{};
					size_t size			= buffer.size;
					const auto & digits = buffer.digits;

					for (size_t i = 0; i < UIntT::WORD_COUNT; ++i)
					{
						constexpr size_t DIGITS = DigitBuffer<WordType, base>::MAX_DIGITS;
						const size_t chunk		= size > DIGITS ? DIGITS : size;
						size_t const start		= size - chunk;
						value[i]				= accumulate<WordType>(base, &digits[start], chunk);
						size -= chunk;
					}

					return value;
				}
			}
		};

		// Detects the base of the number and dispatches to the right implementation.
		template <typename T>
		constexpr T parse_with_prefix_internal(const char * view, std::size_t length)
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

		constexpr std::size_t literal_length(const char * ptr)
		{
			std::size_t length = 0;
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
	constexpr T parse_bigint_internal(const char * view, std::size_t length)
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

} // namespace ccm::_internal::support

/// \endcond

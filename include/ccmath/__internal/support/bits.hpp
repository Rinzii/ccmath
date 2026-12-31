/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

// Support header that brings C++20's <bit> header to C++17.

#pragma once

#include "../config/abi.hpp"
#include "../config/arch/targets/x86.hpp"
#include "../config/compiler/msvc.hpp"
#include "../config/freestanding.hpp"
#include "../cpp/limits.hpp"
#include "../cpp/type_traits.hpp"
#include "../predef/has_builtin.hpp" // IWYU pragma: keep
#include "bit_cast.hpp"				 // IWYU pragma: export
#include "is_constant_evaluated.hpp"
#include "type_traits.hpp"

#if defined(CCMATH_COMPILER_MSVC) && defined(CCM_TARGET_ARCH_X86_64) && !defined(CCM_CONFIG_FREESTANDING)
	#include <intrin.h>
#endif

#include <climits>

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace support
	{
		template <typename T>
		inline constexpr int value_bits = cpp::numeric_limits<T>::digits != 0 ? cpp::numeric_limits<T>::digits : static_cast<int>(sizeof(T) * CHAR_BIT);

		template <typename T, cpp::enable_if_t<traits::ccm_is_unsigned_v<T> && !cpp::is_same_v<T, bool>, bool> = true>
		constexpr bool has_single_bit(T x) noexcept
		{
			return x && !(x & (x - 1));
		}

		template <typename T>
		[[nodiscard]] constexpr cpp::enable_if_t<traits::ccm_is_unsigned_v<T> && !cpp::is_same_v<T, bool>, T> rotl(T value, int count) noexcept
		{
			constexpr int digits = value_bits<T>;
			const int offset	 = count % digits;
			if (offset == 0)
			{
				return value;
			}

			const int left = offset > 0 ? offset : digits + offset;
			return static_cast<T>((value << left) | (value >> (digits - left)));
		}

		template <typename T>
		[[nodiscard]] constexpr cpp::enable_if_t<traits::ccm_is_unsigned_v<T> && !cpp::is_same_v<T, bool>, T> rotr(T value, int count) noexcept
		{
			return rotl(value, -(count % value_bits<T>));
		}

		template <typename T>
		[[nodiscard]] constexpr cpp::enable_if_t<traits::ccm_is_unsigned_v<T>, int> popcount(T value) noexcept
		{
#if CCM_HAS_BUILTIN(__builtin_popcountg)
			return __builtin_popcountg(value);
#else
	#if CCM_HAS_BUILTIN(__builtin_popcount)
			if constexpr (sizeof(T) <= sizeof(unsigned))
			{
				return __builtin_popcount(static_cast<unsigned>(value));
			}
	#endif

	#if CCM_HAS_BUILTIN(__builtin_popcountll)
			if constexpr (sizeof(T) <= sizeof(unsigned long long))
			{
				return __builtin_popcountll(static_cast<unsigned long long>(value));
			}
	#endif

			int count = 0;

			for (int i = 0; i < value_bits<T>; ++i)
			{
				count += static_cast<int>((value >> i) & 1U);
			}

			return count;
#endif
		}

		template <typename T>
		[[nodiscard]] constexpr cpp::enable_if_t<traits::ccm_is_unsigned_v<T>, int> countr_zero(T value)
		{
			constexpr int digits = value_bits<T>;
			if (value == 0)
			{
				return digits;
			}

#if defined(CCMATH_COMPILER_MSVC) && defined(CCM_TARGET_ARCH_X86_64) && !defined(CCM_CONFIG_FREESTANDING)
			if constexpr (digits <= 64)
			{
				if (!is_constant_evaluated())
				{
					unsigned long index{};
					_BitScanForward64(&index, static_cast<unsigned long long>(value));
					return static_cast<int>(index);
				}
			}
#endif

#if CCM_HAS_BUILTIN(__builtin_ctz)
			if constexpr (digits <= cpp::numeric_limits<unsigned>::digits)
			{
				return __builtin_ctz(static_cast<unsigned>(value));
			}
#endif

#if CCM_HAS_BUILTIN(__builtin_ctzll)
			if constexpr (digits <= cpp::numeric_limits<unsigned long long>::digits)
			{
				return __builtin_ctzll(static_cast<unsigned long long>(value));
			}
#endif

#if CCM_HAS_BUILTIN(__builtin_ctzg)
			return __builtin_ctzg(value, digits); // NOLINT
#else											  // !CCM_HAS_BUILTIN(__builtin_ctzg)

			if (value & 0x1)
			{
				return 0;
			}

			// Bisection method
			int zero_bits = 0;
			int shift	  = digits >> 1;
			T mask		  = static_cast<T>(-1) >> shift;

			while (shift)
			{
				if ((value & mask) == 0)
				{
					value >>= shift;
					zero_bits |= shift;
				}

				shift >>= 1;
				mask >>= shift;
			}

			return zero_bits;
#endif											  // CCM_HAS_BUILTIN(__builtin_ctzg)
		}

		template <typename T>
		[[nodiscard]] constexpr cpp::enable_if_t<traits::ccm_is_unsigned_v<T>, int> countl_zero(T value)
		{
			constexpr int digits = value_bits<T>;
			if (value == 0)
			{
				return digits;
			}

#if defined(CCMATH_COMPILER_MSVC) && defined(CCM_TARGET_ARCH_X86_64) && !defined(CCM_CONFIG_FREESTANDING)
			if constexpr (digits <= 64)
			{
				if (!is_constant_evaluated())
				{
					unsigned long index{};
					_BitScanReverse64(&index, static_cast<unsigned long long>(value));
					return digits - 1 - static_cast<int>(index);
				}
			}
#endif

#if CCM_HAS_BUILTIN(__builtin_clz)
			if constexpr (digits <= cpp::numeric_limits<unsigned>::digits)
			{
				return __builtin_clz(static_cast<unsigned>(value)) - (cpp::numeric_limits<unsigned>::digits - digits);
			}
#endif

#if CCM_HAS_BUILTIN(__builtin_clzll)
			if constexpr (digits <= cpp::numeric_limits<unsigned long long>::digits)
			{
				return __builtin_clzll(static_cast<unsigned long long>(value)) - (cpp::numeric_limits<unsigned long long>::digits - digits);
			}
#endif

#if CCM_HAS_BUILTIN(__builtin_clzg)
			return __builtin_clzg(value, digits); // NOLINT
#else											  // !CCM_HAS_BUILTIN(__builtin_clzg)

			// Bisection method
			int zero_bits = 0;

			for (int shift = digits >> 1; shift; shift >>= 1)
			{
				const T upper = static_cast<T>(value >> shift);
				if (upper)
				{
					value = upper;
				}
				else
				{
					zero_bits |= shift;
				}
			}

			return zero_bits;
#endif											  // CCM_HAS_BUILTIN(__builtin_clzg)
		}

		template <typename T>
		[[nodiscard]] constexpr cpp::enable_if_t<traits::ccm_is_unsigned_v<T>, int> countr_one(T value)
		{
			return countr_zero(static_cast<T>(~value));
		}

		template <typename T>
		[[nodiscard]] constexpr cpp::enable_if_t<traits::ccm_is_unsigned_v<T>, int> countl_one(T value)
		{
			return countl_zero(static_cast<T>(~value));
		}

		template <typename T>
		[[nodiscard]] constexpr cpp::enable_if_t<traits::ccm_is_unsigned_v<T>, int> bit_width(T value)
		{
			return value_bits<T> - countl_zero(value);
		}

		template <typename T>
		constexpr cpp::enable_if_t<cpp::is_same_v<T, unsigned char> || cpp::is_same_v<T, unsigned short> || cpp::is_same_v<T, unsigned int> ||
									   cpp::is_same_v<T, unsigned long> || cpp::is_same_v<T, unsigned long long>,
								   T>
		bit_ceil(T x) noexcept
		{
			if (x < 2)
			{
				return 1;
			}

			// Assume we got a good input
			const unsigned n = static_cast<unsigned>(cpp::numeric_limits<T>::digits - countl_zero(static_cast<T>(x - 1U)));

			if constexpr (sizeof(T) >= sizeof(unsigned))
			{
				return T{1} << n;
			}
			else
			{
				const unsigned extra  = cpp::numeric_limits<unsigned>::digits - cpp::numeric_limits<T>::digits;
				const unsigned retVal = 1U << (n + extra);
				return static_cast<T>(retVal >> extra);
			}
		}
	} // namespace support

CCM_END_INTERNAL_NAMESPACE

/// \endcond

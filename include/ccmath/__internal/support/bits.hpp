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

#include "../config/type_support.hpp" // IWYU pragma: keep
#include "../predef/has_builtin.hpp"
#include "bit_cast.hpp" // IWYU pragma: export
#include "type_traits.hpp"

#include <cstddef> // IWYU pragma: keep
#include <cstdint>
#include <limits>
#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::support
{

	template <typename T, std::enable_if_t<traits::ccm_is_unsigned_v<T> && !std::is_same_v<T, bool>, bool> = true>
	constexpr bool has_single_bit(T x) noexcept
	{
		return x && !(x & (x - 1));
	}

	template <typename T>
	[[nodiscard]] constexpr std::enable_if_t<traits::ccm_is_unsigned_v<T> && !std::is_same_v<T, bool>, T> rotl(T value, int count) noexcept
	{
		constexpr int digits = std::numeric_limits<T>::digits;
		const int offset	 = count % digits;
		if (offset == 0)
		{
			return value;
		}

		const int left = offset > 0 ? offset : digits + offset;
		return static_cast<T>((value << left) | (value >> (digits - left)));
	}

	template <typename T>
	[[nodiscard]] constexpr std::enable_if_t<traits::ccm_is_unsigned_v<T> && !std::is_same_v<T, bool>, T> rotr(T value, int count) noexcept
	{
		return rotl(value, -(count % std::numeric_limits<T>::digits));
	}

	template <typename T>
	[[nodiscard]] constexpr std::enable_if_t<traits::ccm_is_unsigned_v<T>, int> popcount(T value) noexcept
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
		for (int i = 0; i < std::numeric_limits<T>::digits; ++i)
		{
			count += static_cast<int>((value >> i) & 1U);
		}

		return count;
#endif
	}

	template <typename T>
	[[nodiscard]] constexpr std::enable_if_t<traits::ccm_is_unsigned_v<T>, int> countr_zero(T value)
	{
		constexpr int digits = std::numeric_limits<T>::digits;
		if (value == 0)
		{
			return digits;
		}

#if CCM_HAS_BUILTIN(__builtin_ctz)
		if constexpr (digits <= std::numeric_limits<unsigned>::digits)
		{
			return __builtin_ctz(static_cast<unsigned>(value));
		}
#endif

#if CCM_HAS_BUILTIN(__builtin_ctzll)
		if constexpr (digits <= std::numeric_limits<unsigned long long>::digits)
		{
			return __builtin_ctzll(static_cast<unsigned long long>(value));
		}
#endif

#if CCM_HAS_BUILTIN(__builtin_ctzg)
		return __builtin_ctzg(value, digits); // NOLINT
#else										  // !CCM_HAS_BUILTIN(__builtin_ctzg)

		if (value & 0x1)
		{
			return 0;
		}

		// Bisection method
		int zero_bits = 0;
		int shift	  = digits >> 1;
		T mask		  = std::numeric_limits<T>::max() >> shift;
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
#endif										  // CCM_HAS_BUILTIN(__builtin_ctzg)
	}

	template <typename T>
	[[nodiscard]] constexpr std::enable_if_t<traits::ccm_is_unsigned_v<T>, int> countl_zero(T value)
	{
		constexpr int digits = std::numeric_limits<T>::digits;
		if (value == 0)
		{
			return digits;
		}

#if CCM_HAS_BUILTIN(__builtin_clz)
		if constexpr (digits <= std::numeric_limits<unsigned>::digits)
		{
			return __builtin_clz(static_cast<unsigned>(value)) - (std::numeric_limits<unsigned>::digits - digits);
		}
#endif

#if CCM_HAS_BUILTIN(__builtin_clzll)
		if constexpr (digits <= std::numeric_limits<unsigned long long>::digits)
		{
			return __builtin_clzll(static_cast<unsigned long long>(value)) - (std::numeric_limits<unsigned long long>::digits - digits);
		}
#endif

#if CCM_HAS_BUILTIN(__builtin_clzg)
		return __builtin_clzg(value, digits); // NOLINT
#else										  // !CCM_HAS_BUILTIN(__builtin_clzg)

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
#endif										  // CCM_HAS_BUILTIN(__builtin_clzg)
	}

	template <typename T>
	[[nodiscard]] constexpr std::enable_if_t<traits::ccm_is_unsigned_v<T>, int> countr_one(T value)
	{
		return countr_zero(static_cast<T>(~value));
	}

	template <typename T>
	[[nodiscard]] constexpr std::enable_if_t<traits::ccm_is_unsigned_v<T>, int> countl_one(T value)
	{
		return countl_zero(static_cast<T>(~value));
	}

	template <typename T>
	[[nodiscard]] constexpr std::enable_if_t<traits::ccm_is_unsigned_v<T>, int> bit_width(T value)
	{
		return std::numeric_limits<T>::digits - countl_zero(value);
	}

	template <typename T>
	constexpr std::enable_if_t<std::is_same_v<T, unsigned char> || std::is_same_v<T, unsigned short> || std::is_same_v<T, unsigned int> ||
								   std::is_same_v<T, unsigned long> || std::is_same_v<T, unsigned long long>,
							   T>
	bit_ceil(T x) noexcept
	{
		if (x < 2)
		{
			return 1;
		}

		// Assume we got a good input
		const unsigned n = static_cast<unsigned>(std::numeric_limits<T>::digits - countl_zero(static_cast<T>(x - 1U)));

		if constexpr (sizeof(T) >= sizeof(unsigned))
		{
			return T{1} << n;
		}
		else
		{
			const unsigned extra  = std::numeric_limits<unsigned>::digits - std::numeric_limits<T>::digits;
			const unsigned retVal = 1U << (n + extra);
			return static_cast<T>(retVal >> extra);
		}
	}

} // namespace ccm::_internal::support

/// \endcond

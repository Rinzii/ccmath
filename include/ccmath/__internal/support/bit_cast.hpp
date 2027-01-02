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

#include "../config/abi.hpp"
#include "../config/type_support.hpp" // IWYU pragma: keep
#include "../cpp/cstdint.hpp"
#include "../cpp/type_traits.hpp"
#include "../predef/has_builtin.hpp"
#include "is_constant_evaluated.hpp"

// Fall back to compiler versions when the builtin probe is unavailable.
#ifndef CCMATH_HAS_BUILTIN_BIT_CAST
	#if CCM_HAS_BUILTIN(__builtin_bit_cast)
		#define CCMATH_HAS_BUILTIN_BIT_CAST
	#elif defined(__NVCOMPILER) || defined(__NVCOMPILER_LLVM__)
		#if __NVCOMPILER_MAJOR__ > 22 || (__NVCOMPILER_MAJOR__ == 22 && __NVCOMPILER_MINOR__ >= 7)
			#define CCMATH_HAS_BUILTIN_BIT_CAST
		#endif
	#elif defined(_MSC_VER) && !defined(__clang__) && !defined(__CUDACC__) && _MSC_VER >= 1927
		#define CCMATH_HAS_BUILTIN_BIT_CAST
	#endif
#endif

#ifndef CCMATH_HAS_BUILTIN_BIT_CAST
	#error "CCMath requires compiler support for __builtin_bit_cast in constant expressions."
#endif

/// \cond CCMATH_INTERNAL
#if defined(__clang__) && defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT80)
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace support::detail
	{
		template <typename To, typename From>
		constexpr To bit_cast_float80_constexpr(const From & from) noexcept
		{
			// Integer storage supplies every bit of the x87 value.
			if constexpr (cpp::is_same_v<To, long double>) // NOLINT(bugprone-branch-clone)
			{
				return __builtin_bit_cast(To, from);
			}
			else
			{
				// Copy only the 80 value bits so indeterminate x87 padding stays out of the integer.
				struct byte_buffer
				{
					unsigned char bytes[sizeof(From)];
				};

				const byte_buffer buffer = __builtin_bit_cast(byte_buffer, from);

				constexpr cpp::size_t used_bytes = 10; // 1 sign + 15 exponent + 64 significand bits, low end first
				byte_buffer storage{};
				for (cpp::size_t i = 0; i < used_bytes; ++i)
				{
					storage.bytes[i] = buffer.bytes[i];
				}

				return __builtin_bit_cast(To, storage);
			}
		}
	} // namespace support::detail

CCM_END_INTERNAL_NAMESPACE
#endif

CCM_BEGIN_INTERNAL_NAMESPACE

	namespace builtin
	{
		template <typename To, typename From, typename = void>
		inline constexpr bool has_runtime_bit_cast = false;

		template <typename To, typename From>
		inline constexpr bool has_runtime_bit_cast<To, From, cpp::enable_if_t<sizeof(To) == sizeof(From)>> =
			!cpp::is_array_v<To> && cpp::is_trivially_copyable_v<To> && cpp::is_trivially_copyable_v<From>;

		template <typename T>
		inline constexpr bool is_constexpr_bit_cast_type =
			!cpp::is_union_v<T> && !cpp::is_pointer_v<T> && !cpp::is_member_pointer_v<T> && !cpp::is_volatile_v<T>;

		template <typename To, typename From>
		inline constexpr bool has_constexpr_bit_cast =
			has_runtime_bit_cast<To, From> && is_constexpr_bit_cast_type<To> && is_constexpr_bit_cast_type<cpp::remove_all_extents_t<From>>;

		template <typename To, typename From>
		[[nodiscard]] constexpr auto bit_cast_ct(const From & from) noexcept -> cpp::enable_if_t<has_constexpr_bit_cast<To, From>, To>
		{
#if defined(__clang__) && defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT80)
			if constexpr (cpp::is_same_v<From, long double> || cpp::is_same_v<To, long double>)
			{
				return support::detail::bit_cast_float80_constexpr<To>(from);
			}
#endif

			return __builtin_bit_cast(To, from);
		}

		template <typename To, typename From>
		[[nodiscard]] auto bit_cast_rt(const From & from) noexcept -> cpp::enable_if_t<has_runtime_bit_cast<To, From>, To>
		{
			return __builtin_bit_cast(To, from);
		}
	} // namespace builtin

	namespace support
	{
		template <typename To, typename From>
		[[nodiscard]] constexpr auto bit_cast(const From & from) noexcept -> cpp::enable_if_t<builtin::has_runtime_bit_cast<To, From>, To>
		{
			if constexpr (builtin::has_constexpr_bit_cast<To, From>)
			{
				if (is_constant_evaluated())
				{
					return builtin::bit_cast_ct<To>(from);
				}
			}

			return builtin::bit_cast_rt<To>(from);
		}
	} // namespace support

CCM_END_INTERNAL_NAMESPACE

/// \endcond

#undef CCMATH_HAS_BUILTIN_BIT_CAST

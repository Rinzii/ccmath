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

#include "../config/type_support.hpp" // IWYU pragma: keep
#include "../predef/has_builtin.hpp"
#include "is_constant_evaluated.hpp"

#include <type_traits>

#if defined(__clang__) && defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT80)
	#include <cstddef>
#endif

/// CCMATH_HAS_BUILTIN_BIT_CAST
/// This is a macro that is defined if the compiler has __builtin_bit_cast
///
/// Compilers with Support:
/// - GCC 11.1+
/// - Clang 9.0+
/// - Apple Clang 21.0+
/// - Clang-CL 9.0+
/// - Intel DPC++/C++ 2021.1.2+
/// - NVIDIA HPC 22.7+
/// - MSVC 19.27+
/// - AMD AOCC 3.2+
/// - EDG 6.5+ in GNU mode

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
namespace ccm::_internal::support::detail
{
	template <typename To, typename From>
	constexpr To bit_cast_float80_constexpr(const From & from) noexcept
	{
		// Rebuilding a long double from its integer storage is safe in a constant expression: every
		// bit of the result is sourced from the determinate integer, so the intrinsic handles it.
		if constexpr (std::is_same_v<To, long double>) // NOLINT(bugprone-branch-clone)
		{
			return __builtin_bit_cast(To, from);
		}
		else
		{
			// The other direction cannot go through a single __builtin_bit_cast. An x87 80-bit long
			// double carries indeterminate padding bytes, and those bytes may not initialize an
			// integer in a constant expression. To inspect the underlying bits we bit-cast the value
			// into a byte array matching its exact memory layout, then assemble the storage integer
			// from just the 80 bits the format actually uses, never touching the padding.
			struct byte_buffer
			{
				unsigned char bytes[sizeof(From)];
			};

			const byte_buffer buffer = __builtin_bit_cast(byte_buffer, from);

			constexpr std::size_t used_bytes = 10; // 1 sign + 15 exponent + 64 significand bits, low end first
			byte_buffer storage{};
			for (std::size_t i = 0; i < used_bytes; ++i)
			{
				storage.bytes[i] = buffer.bytes[i];
			}

			return __builtin_bit_cast(To, storage);
		}
	}
} // namespace ccm::_internal::support::detail
#endif

namespace ccm::_internal::builtin
{

	template <typename To, typename From, typename = void>
	inline constexpr bool has_runtime_bit_cast = false;

	template <typename To, typename From>
	inline constexpr bool has_runtime_bit_cast<To, From, std::enable_if_t<sizeof(To) == sizeof(From)>> =
		!std::is_array_v<To> && std::is_trivially_copyable_v<To> && std::is_trivially_copyable_v<From>;

	template <typename T>
	inline constexpr bool is_constexpr_bit_cast_type = !std::is_union_v<T> && !std::is_pointer_v<T> && !std::is_member_pointer_v<T> && !std::is_volatile_v<T>;

	template <typename To, typename From>
	inline constexpr bool has_constexpr_bit_cast =
		has_runtime_bit_cast<To, From> && is_constexpr_bit_cast_type<To> && is_constexpr_bit_cast_type<std::remove_all_extents_t<From>>;

	template <typename To, typename From>
	[[nodiscard]] constexpr auto bit_cast_ct(const From & from) noexcept -> std::enable_if_t<has_constexpr_bit_cast<To, From>, To>
	{
#if defined(__clang__) && defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT80)
		if constexpr (std::is_same_v<From, long double> || std::is_same_v<To, long double>)
		{
			return support::detail::bit_cast_float80_constexpr<To>(from);
		}
#endif

		return __builtin_bit_cast(To, from);
	}

	template <typename To, typename From>
	[[nodiscard]] auto bit_cast_rt(const From & from) noexcept -> std::enable_if_t<has_runtime_bit_cast<To, From>, To>
	{
		return __builtin_bit_cast(To, from);
	}

} // namespace ccm::_internal::builtin

namespace ccm::_internal::support
{
	template <typename To, typename From>
	[[nodiscard]] constexpr auto bit_cast(const From & from) noexcept -> std::enable_if_t<builtin::has_runtime_bit_cast<To, From>, To>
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
} // namespace ccm::_internal::support

/// \endcond

#undef CCMATH_HAS_BUILTIN_BIT_CAST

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

// ReSharper disable once CppUnusedIncludeDirective
#include "../../../__internal/math/accel/builtins/builtin_helpers.hpp"
#include "../../../__internal/support/always_false.hpp"

#include <type_traits>

/// CCMATH_HAS_CONSTEXPR_BUILTIN_REMAINDER
/// Defined when __builtin_remainder can be evaluated in a constant expression.
///
/// Compilers with Support:
/// - GCC 5.1+

#ifndef CCMATH_HAS_CONSTEXPR_BUILTIN_REMAINDER
	#if defined(__GNUC__) && !defined(__clang__) && !defined(__NVCOMPILER) && !defined(__EDG__) && __GNUC__ >= 5
		#define CCMATH_HAS_CONSTEXPR_BUILTIN_REMAINDER
	#elif defined(__clang__) && defined(__has_constexpr_builtin)
		#if __has_constexpr_builtin(__builtin_remainder)
			#define CCMATH_HAS_CONSTEXPR_BUILTIN_REMAINDER
		#endif
	#endif
#endif

/// CCMATH_HAS_BUILTIN_REMAINDER
/// Defined when the compiler accepts __builtin_remainder.
///
/// Compilers with Support:
/// - GCC 5.1+
/// - Clang 3.5+
/// - Apple Clang 21.0+
/// - AMD AOCC 3.2+
/// - Intel DPC++/C++ 2021.1.2+
/// - NVIDIA HPC 22.7+
/// - EDG 6.5+ in GNU mode

#ifndef CCMATH_HAS_BUILTIN_REMAINDER
	#if defined(__NVCOMPILER)
		#if (__NVCOMPILER_MAJOR__ > 22 || (__NVCOMPILER_MAJOR__ == 22 && __NVCOMPILER_MINOR__ >= 7))
			#define CCMATH_HAS_BUILTIN_REMAINDER
		#endif
	#elif defined(__EDG__) && !defined(__clang__) && defined(__GNUC__)
		#if __EDG_VERSION__ >= 605
			#define CCMATH_HAS_BUILTIN_REMAINDER
		#endif
	#elif defined(__clang__) && defined(__has_builtin)
		#if __has_builtin(__builtin_remainder)
			#define CCMATH_HAS_BUILTIN_REMAINDER
		#endif
	#elif defined(__GNUC__) && !defined(__clang__)
		#if __GNUC__ >= 5
			#define CCMATH_HAS_BUILTIN_REMAINDER
		#endif
	#endif
#endif

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::builtin
{

	// clang-format off
    template <typename T>
    inline constexpr bool has_constexpr_remainder =
#ifdef CCMATH_HAS_CONSTEXPR_BUILTIN_REMAINDER
        is_valid_platform_dependent_builtin_type<T>;
#else
        false;
#endif
	// clang-format on

	template <typename T>
	inline constexpr bool has_runtime_remainder =
#ifdef CCMATH_HAS_BUILTIN_REMAINDER
		is_valid_platform_dependent_builtin_type<T>;
#else
		false;
#endif

	template <typename T>
	constexpr auto remainder_ct(T x, T y) -> std::enable_if_t<has_constexpr_remainder<T>, T>
	{
		if constexpr (std::is_same_v<T, float>)
		{
			return __builtin_remainderf(x, y);
		}
		else if constexpr (std::is_same_v<T, double>)
		{
			return __builtin_remainder(x, y);
		}
		else if constexpr (std::is_same_v<T, long double>)
		{
			return __builtin_remainderl(x, y);
		}
		else
		{
			static_assert(support::always_false<T>, "Unsupported type for remainder");
			return T{};
		}
	}

	template <typename T>
	auto remainder_rt(T x, T y) -> std::enable_if_t<has_runtime_remainder<T>, T>
	{
		if constexpr (std::is_same_v<T, float>)
		{
			return __builtin_remainderf(x, y);
		}
		else if constexpr (std::is_same_v<T, double>)
		{
			return __builtin_remainder(x, y);
		}
		else if constexpr (std::is_same_v<T, long double>)
		{
			return __builtin_remainderl(x, y);
		}
		else
		{
			static_assert(support::always_false<T>, "Unsupported type for remainder");
			return T{};
		}
	}

} // namespace ccm::_internal::builtin

/// \endcond

#undef CCMATH_HAS_CONSTEXPR_BUILTIN_REMAINDER
#undef CCMATH_HAS_BUILTIN_REMAINDER

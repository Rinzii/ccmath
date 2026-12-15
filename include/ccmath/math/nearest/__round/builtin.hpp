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

/// CCMATH_HAS_CONSTEXPR_BUILTIN_ROUND
/// Defined when __builtin_round can be evaluated in a constant expression.
///
/// Compilers with Support:
/// - GCC 5.1+

#ifndef CCMATH_HAS_CONSTEXPR_BUILTIN_ROUND
	#if defined(__GNUC__) && !defined(__clang__) && !defined(__NVCOMPILER) && !defined(__EDG__) && __GNUC__ >= 5
		#define CCMATH_HAS_CONSTEXPR_BUILTIN_ROUND
	#elif defined(__clang__) && defined(__has_constexpr_builtin)
		#if __has_constexpr_builtin(__builtin_round)
			#define CCMATH_HAS_CONSTEXPR_BUILTIN_ROUND
		#endif
	#endif
#endif

/// CCMATH_HAS_CONSTEXPR_BUILTIN_LROUND
/// Defined when __builtin_lround can be evaluated in a constant expression.
///
/// Compilers with Support:
/// - GCC 5.1+

#ifndef CCMATH_HAS_CONSTEXPR_BUILTIN_LROUND
	#if defined(__GNUC__) && !defined(__clang__) && !defined(__NVCOMPILER) && !defined(__EDG__) && __GNUC__ >= 5
		#define CCMATH_HAS_CONSTEXPR_BUILTIN_LROUND
	#elif defined(__clang__) && defined(__has_constexpr_builtin)
		#if __has_constexpr_builtin(__builtin_lround)
			#define CCMATH_HAS_CONSTEXPR_BUILTIN_LROUND
		#endif
	#endif
#endif

/// CCMATH_HAS_BUILTIN_ROUND
/// Defined when the compiler accepts __builtin_round.
///
/// Compilers with Support:
/// - GCC 5.1+
/// - Clang 3.5+
/// - Apple Clang 21.0+
/// - AMD AOCC 3.2+
/// - Intel DPC++/C++ 2021.1.2+
/// - NVIDIA HPC 22.7+
/// - EDG 6.5+ in GNU mode

#ifndef CCMATH_HAS_BUILTIN_ROUND
	#if defined(__NVCOMPILER)
		#if (__NVCOMPILER_MAJOR__ > 22 || (__NVCOMPILER_MAJOR__ == 22 && __NVCOMPILER_MINOR__ >= 7))
			#define CCMATH_HAS_BUILTIN_ROUND
		#endif
	#elif defined(__EDG__) && !defined(__clang__) && defined(__GNUC__)
		#if __EDG_VERSION__ >= 605
			#define CCMATH_HAS_BUILTIN_ROUND
		#endif
	#elif defined(__clang__) && defined(__has_builtin)
		#if __has_builtin(__builtin_round)
			#define CCMATH_HAS_BUILTIN_ROUND
		#endif
	#elif defined(__GNUC__) && !defined(__clang__)
		#if __GNUC__ >= 5
			#define CCMATH_HAS_BUILTIN_ROUND
		#endif
	#endif
#endif

/// CCMATH_HAS_BUILTIN_LROUND
/// Defined when the compiler accepts __builtin_lround.
///
/// Compilers with Support:
/// - GCC 5.1+
/// - Clang 3.5+
/// - Apple Clang 21.0+
/// - AMD AOCC 3.2+
/// - Intel DPC++/C++ 2021.1.2+
/// - NVIDIA HPC 22.7+
/// - EDG 6.5+ in GNU mode

#ifndef CCMATH_HAS_BUILTIN_LROUND
	#if defined(__NVCOMPILER)
		#if (__NVCOMPILER_MAJOR__ > 22 || (__NVCOMPILER_MAJOR__ == 22 && __NVCOMPILER_MINOR__ >= 7))
			#define CCMATH_HAS_BUILTIN_LROUND
		#endif
	#elif defined(__EDG__) && !defined(__clang__) && defined(__GNUC__)
		#if __EDG_VERSION__ >= 605
			#define CCMATH_HAS_BUILTIN_LROUND
		#endif
	#elif defined(__clang__) && defined(__has_builtin)
		#if __has_builtin(__builtin_lround)
			#define CCMATH_HAS_BUILTIN_LROUND
		#endif
	#elif defined(__GNUC__) && !defined(__clang__)
		#if __GNUC__ >= 5
			#define CCMATH_HAS_BUILTIN_LROUND
		#endif
	#endif
#endif

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::builtin
{

	// clang-format off
	template <typename T>
	inline constexpr bool has_constexpr_round =
		#ifdef CCMATH_HAS_CONSTEXPR_BUILTIN_ROUND
			is_valid_builtin_type<T>;
		#else
			false;
		#endif

	template <typename T>
	inline constexpr bool has_constexpr_lround =
		#ifdef CCMATH_HAS_CONSTEXPR_BUILTIN_LROUND
			is_valid_builtin_type<T>;
		#else
			false;
		#endif
	// clang-format on

	template <typename T>
	inline constexpr bool has_runtime_round =
#ifdef CCMATH_HAS_BUILTIN_ROUND
		is_valid_builtin_type<T>;
#else
		false;
#endif

	template <typename T>
	inline constexpr bool has_runtime_lround =
#ifdef CCMATH_HAS_BUILTIN_LROUND
		is_valid_builtin_type<T>;
#else
		false;
#endif

	template <typename T>
	constexpr auto round_ct(T x) -> std::enable_if_t<has_constexpr_round<T>, T>
	{
		if constexpr (std::is_same_v<T, float>)
		{
			return __builtin_roundf(x);
		}
		else if constexpr (std::is_same_v<T, double>)
		{
			return __builtin_round(x);
		}
		else if constexpr (std::is_same_v<T, long double>)
		{
			return __builtin_roundl(x);
		}
		else
		{
			static_assert(support::always_false<T>, "Unsupported type for round");
			return T{};
		}
	}

	template <typename T>
	constexpr auto lround_ct(T x) -> std::enable_if_t<has_constexpr_lround<T>, T>
	{
		if constexpr (std::is_same_v<T, float>)
		{
			return __builtin_lroundf(x);
		}
		else if constexpr (std::is_same_v<T, double>)
		{
			return __builtin_lround(x);
		}
		else if constexpr (std::is_same_v<T, long double>)
		{
			return __builtin_lroundl(x);
		}
		else
		{
			static_assert(support::always_false<T>, "Unsupported type for lround");
			return T{};
		}
	}

	template <typename T>
	auto round_rt(T x) -> std::enable_if_t<has_runtime_round<T>, T>
	{
		if constexpr (std::is_same_v<T, float>)
		{
			return __builtin_roundf(x);
		}
		else if constexpr (std::is_same_v<T, double>)
		{
			return __builtin_round(x);
		}
		else if constexpr (std::is_same_v<T, long double>)
		{
			return __builtin_roundl(x);
		}
		else
		{
			static_assert(support::always_false<T>, "Unsupported type for round");
			return T{};
		}
	}

	template <typename T>
	auto lround_rt(T x) -> std::enable_if_t<has_runtime_lround<T>, T>
	{
		if constexpr (std::is_same_v<T, float>)
		{
			return __builtin_lroundf(x);
		}
		else if constexpr (std::is_same_v<T, double>)
		{
			return __builtin_lround(x);
		}
		else if constexpr (std::is_same_v<T, long double>)
		{
			return __builtin_lroundl(x);
		}
		else
		{
			static_assert(support::always_false<T>, "Unsupported type for lround");
			return T{};
		}
	}

} // namespace ccm::_internal::builtin

/// \endcond

#undef CCMATH_HAS_CONSTEXPR_BUILTIN_ROUND
#undef CCMATH_HAS_CONSTEXPR_BUILTIN_LROUND
#undef CCMATH_HAS_BUILTIN_LROUND
#undef CCMATH_HAS_BUILTIN_ROUND

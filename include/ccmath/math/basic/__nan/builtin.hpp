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

#include "../../../__internal/config/compiler/msvc.hpp"
#include "../../../__internal/config/type_support.hpp" // IWYU pragma: keep
// ReSharper disable once CppUnusedIncludeDirective
#include "../../../__internal/math/accel/builtins/builtin_helpers.hpp"
#include "../../../__internal/support/always_false.hpp"

#include <type_traits>

/// CCMATH_HAS_CONSTEXPR_BUILTIN_NAN
/// Defined when __builtin_nan can be evaluated in a constant expression.
///
/// Compilers with Support:
/// - GCC 5.1+
/// - EDG 6.8+ in GNU mode
/// - NVIDIA HPC 26.3+

#ifndef CCMATH_HAS_CONSTEXPR_BUILTIN_NAN
	#if defined(CCMATH_COMPILER_MSVC) && CCMATH_COMPILER_MSVC_VER >= 1927
		#define CCMATH_HAS_CONSTEXPR_BUILTIN_NAN
	#elif defined(__clang__) && defined(__has_constexpr_builtin)
		#if __has_constexpr_builtin(__builtin_nanf) && __has_constexpr_builtin(__builtin_nan) && __has_constexpr_builtin(__builtin_nanl)
			#define CCMATH_HAS_CONSTEXPR_BUILTIN_NAN
		#endif
	#elif defined(__GNUC__) && !defined(__clang__) && !defined(__NVCOMPILER) && !defined(__EDG__) && __GNUC__ >= 5
		#define CCMATH_HAS_CONSTEXPR_BUILTIN_NAN
	#elif defined(__NVCOMPILER) && (__NVCOMPILER_MAJOR__ > 26 || (__NVCOMPILER_MAJOR__ == 26 && __NVCOMPILER_MINOR__ >= 3))
		#define CCMATH_HAS_CONSTEXPR_BUILTIN_NAN
	#elif defined(__EDG__) && !defined(__NVCOMPILER) && !defined(__clang__) && defined(__GNUC__) && __EDG_VERSION__ >= 608
		#define CCMATH_HAS_CONSTEXPR_BUILTIN_NAN
	#endif
#endif

/// CCMATH_HAS_BUILTIN_NAN
/// Defined when the compiler accepts __builtin_nan.
///
/// Compilers with Support:
/// - GCC 5.1+
/// - Clang 3.5+
/// - Apple Clang 21.0+
/// - AMD AOCC 3.2+
/// - Intel DPC++/C++ 2021.1.2+
/// - NVIDIA HPC 22.7+
/// - EDG 6.5+ in GNU mode

#ifndef CCMATH_HAS_BUILTIN_NAN
	#if defined(CCMATH_HAS_CONSTEXPR_BUILTIN_NAN)
		#define CCMATH_HAS_BUILTIN_NAN
	#elif defined(__NVCOMPILER)
		#if (__NVCOMPILER_MAJOR__ > 22 || (__NVCOMPILER_MAJOR__ == 22 && __NVCOMPILER_MINOR__ >= 7))
			#define CCMATH_HAS_BUILTIN_NAN
		#endif
	#elif defined(__EDG__) && !defined(__clang__) && defined(__GNUC__)
		#if __EDG_VERSION__ >= 605
			#define CCMATH_HAS_BUILTIN_NAN
		#endif
	#elif defined(__clang__) && defined(__has_builtin)
		#if __has_builtin(__builtin_nanf) && __has_builtin(__builtin_nan) && __has_builtin(__builtin_nanl)
			#define CCMATH_HAS_BUILTIN_NAN
		#endif
	#elif defined(__GNUC__) && !defined(__clang__)
		#if __GNUC__ >= 5
			#define CCMATH_HAS_BUILTIN_NAN
		#endif
	#endif
#endif

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::builtin
{

	// clang-format off
	template <typename T>
	inline constexpr bool has_constexpr_nan =
		#ifdef CCMATH_HAS_CONSTEXPR_BUILTIN_NAN
		is_valid_builtin_type<T>;
	#else
			false;
	#endif
	// clang-format on

	template <typename T>
	inline constexpr bool has_runtime_nan =
#ifdef CCMATH_HAS_BUILTIN_NAN
		is_valid_builtin_type<T>;
#else
		false;
#endif

#ifdef CCMATH_HAS_BUILTIN_NAN
	template <typename T>
	constexpr T nan_builtin()
	{
		if constexpr (std::is_same_v<T, float>)
		{
			return __builtin_nanf("");
		}
		else if constexpr (std::is_same_v<T, double>)
		{
			return __builtin_nan("");
		}
		else if constexpr (std::is_same_v<T, long double>)
		{
	#ifdef CCM_TYPES_LONG_DOUBLE_IS_FLOAT64
			return static_cast<long double>(__builtin_nan(""));
	#else
			return __builtin_nanl("");
	#endif
		}
		else
		{
			static_assert(support::always_false<T>, "Unsupported type for nan");
			return T{};
		}
	}
#else
	template <typename T>
	constexpr T nan_builtin() = delete;
#endif

	template <typename T>
	constexpr auto nan_ct() -> std::enable_if_t<has_constexpr_nan<T>, T>
	{
		return nan_builtin<T>();
	}

	template <typename T>
	auto nan_rt() -> std::enable_if_t<has_runtime_nan<T>, T>
	{
		return nan_builtin<T>();
	}

} // namespace ccm::_internal::builtin

/// \endcond

#undef CCMATH_HAS_CONSTEXPR_BUILTIN_NAN
#undef CCMATH_HAS_BUILTIN_NAN

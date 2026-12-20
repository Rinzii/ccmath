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

#include <type_traits>

/// CCMATH_HAS_CONSTEXPR_BUILTIN_ISFINITE
/// Defined when __builtin_isfinite can be evaluated in a constant expression.
///
/// Compilers with Support:
/// - GCC 5.1+
/// - Clang 3.5+
/// - Apple Clang 21.0+
/// - AMD AOCC 3.2+
/// - Intel DPC++/C++ 2021.1.2+
/// - EDG 6.5+ in GNU mode
/// - NVIDIA HPC 22.7+

#ifndef CCMATH_HAS_CONSTEXPR_BUILTIN_ISFINITE
	#if defined(__GNUC__) && !defined(__clang__) && !defined(__NVCOMPILER) && !defined(__EDG__) && __GNUC__ >= 5
		#define CCMATH_HAS_CONSTEXPR_BUILTIN_ISFINITE
	#elif defined(__clang__) && defined(__has_constexpr_builtin)
		#if __has_constexpr_builtin(__builtin_isfinite)
			#define CCMATH_HAS_CONSTEXPR_BUILTIN_ISFINITE
		#endif
	#elif defined(__clang__) && !defined(__apple_build_version__) && (__clang_major__ > 3 || (__clang_major__ == 3 && __clang_minor__ >= 5))
		#define CCMATH_HAS_CONSTEXPR_BUILTIN_ISFINITE
	#elif defined(__NVCOMPILER) && (__NVCOMPILER_MAJOR__ > 22 || (__NVCOMPILER_MAJOR__ == 22 && __NVCOMPILER_MINOR__ >= 7))
		#define CCMATH_HAS_CONSTEXPR_BUILTIN_ISFINITE
	#elif defined(__EDG__) && !defined(__NVCOMPILER) && !defined(__clang__) && defined(__GNUC__) && __EDG_VERSION__ >= 605
		#define CCMATH_HAS_CONSTEXPR_BUILTIN_ISFINITE
	#endif
#endif

/// CCMATH_HAS_BUILTIN_ISFINITE
/// Defined when the compiler accepts __builtin_isfinite.
///
/// Compilers with Support:
/// - GCC 5.1+
/// - Clang 3.5+
/// - Apple Clang 21.0+
/// - AMD AOCC 3.2+
/// - Intel DPC++/C++ 2021.1.2+
/// - NVIDIA HPC 22.7+
/// - EDG 6.5+ in GNU mode

#ifndef CCMATH_HAS_BUILTIN_ISFINITE
	#if defined(__NVCOMPILER)
		#if (__NVCOMPILER_MAJOR__ > 22 || (__NVCOMPILER_MAJOR__ == 22 && __NVCOMPILER_MINOR__ >= 7))
			#define CCMATH_HAS_BUILTIN_ISFINITE
		#endif
	#elif defined(__EDG__) && !defined(__clang__) && defined(__GNUC__)
		#if __EDG_VERSION__ >= 605
			#define CCMATH_HAS_BUILTIN_ISFINITE
		#endif
	#elif defined(__clang__) && defined(__has_builtin)
		#if __has_builtin(__builtin_isfinite)
			#define CCMATH_HAS_BUILTIN_ISFINITE
		#endif
	#elif defined(__GNUC__) && !defined(__clang__)
		#if __GNUC__ >= 5
			#define CCMATH_HAS_BUILTIN_ISFINITE
		#endif
	#endif
#endif

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::builtin
{

	// clang-format off
    template <typename T>
    inline constexpr bool has_constexpr_isfinite =
#ifdef CCMATH_HAS_CONSTEXPR_BUILTIN_ISFINITE
        is_valid_comparison_builtin_type<T>;
#else
        false;
#endif
	// clang-format on

	template <typename T>
	inline constexpr bool has_runtime_isfinite =
#ifdef CCMATH_HAS_BUILTIN_ISFINITE
		is_valid_comparison_builtin_type<T>;
#else
		false;
#endif

	template <typename T>
	constexpr auto isfinite_ct(T x) -> std::enable_if_t<has_constexpr_isfinite<T>, bool>
	{
		return __builtin_isfinite(x);
	}

	template <typename T>
	auto isfinite_rt(T x) -> std::enable_if_t<has_runtime_isfinite<T>, bool>
	{
		return __builtin_isfinite(x);
	}

} // namespace ccm::_internal::builtin

/// \endcond

#undef CCMATH_HAS_CONSTEXPR_BUILTIN_ISFINITE
#undef CCMATH_HAS_BUILTIN_ISFINITE

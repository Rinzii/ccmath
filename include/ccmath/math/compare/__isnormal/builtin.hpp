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

/// CCMATH_HAS_CONSTEXPR_BUILTIN_ISNORMAL
/// Defined when __builtin_isnormal can be evaluated in a constant expression.
///
/// Compilers with Support:
/// - GCC 5.1+ (not riscv64 GCC 15+)
/// - Clang 3.5+
/// - Apple Clang 21.0+
/// - AMD AOCC 3.2+
/// - Intel DPC++/C++ 2021.1.2+
/// - EDG 6.5+ in GNU mode
/// - NVIDIA HPC 22.7+

#ifndef CCMATH_HAS_CONSTEXPR_BUILTIN_ISNORMAL
	#if defined(__GNUC__) && !defined(__clang__) && !defined(__NVCOMPILER) && !defined(__EDG__) && __GNUC__ >= 5 && !(defined(__riscv) && __GNUC__ >= 15)
		#define CCMATH_HAS_CONSTEXPR_BUILTIN_ISNORMAL
	#elif defined(__clang__) && defined(__has_constexpr_builtin)
		#if __has_constexpr_builtin(__builtin_isnormal)
			#define CCMATH_HAS_CONSTEXPR_BUILTIN_ISNORMAL
		#endif
	#elif defined(__clang__) && !defined(__apple_build_version__) && (__clang_major__ > 3 || (__clang_major__ == 3 && __clang_minor__ >= 5))
		#define CCMATH_HAS_CONSTEXPR_BUILTIN_ISNORMAL
	#elif defined(__NVCOMPILER) && (__NVCOMPILER_MAJOR__ > 22 || (__NVCOMPILER_MAJOR__ == 22 && __NVCOMPILER_MINOR__ >= 7))
		#define CCMATH_HAS_CONSTEXPR_BUILTIN_ISNORMAL
	#elif defined(__EDG__) && !defined(__NVCOMPILER) && !defined(__clang__) && defined(__GNUC__) && __EDG_VERSION__ >= 605
		#define CCMATH_HAS_CONSTEXPR_BUILTIN_ISNORMAL
	#endif
#endif

/// CCMATH_HAS_BUILTIN_ISNORMAL
/// Defined when the compiler accepts __builtin_isnormal.
///
/// Compilers with Support:
/// - GCC 5.1+
/// - Clang 3.5+
/// - Apple Clang 21.0+
/// - AMD AOCC 3.2+
/// - Intel DPC++/C++ 2021.1.2+
/// - NVIDIA HPC 22.7+
/// - EDG 6.5+ in GNU mode

#ifndef CCMATH_HAS_BUILTIN_ISNORMAL
	#if defined(__NVCOMPILER)
		#if (__NVCOMPILER_MAJOR__ > 22 || (__NVCOMPILER_MAJOR__ == 22 && __NVCOMPILER_MINOR__ >= 7))
			#define CCMATH_HAS_BUILTIN_ISNORMAL
		#endif
	#elif defined(__EDG__) && !defined(__clang__) && defined(__GNUC__)
		#if __EDG_VERSION__ >= 605
			#define CCMATH_HAS_BUILTIN_ISNORMAL
		#endif
	#elif defined(__clang__) && defined(__has_builtin)
		#if __has_builtin(__builtin_isnormal)
			#define CCMATH_HAS_BUILTIN_ISNORMAL
		#endif
	#elif defined(__GNUC__) && !defined(__clang__)
		#if __GNUC__ >= 5
			#define CCMATH_HAS_BUILTIN_ISNORMAL
		#endif
	#endif
#endif

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::builtin
{

	// clang-format off
    template <typename T>
    inline constexpr bool has_constexpr_isnormal =
#ifdef CCMATH_HAS_CONSTEXPR_BUILTIN_ISNORMAL
        is_valid_builtin_type<T>;
#else
        false;
#endif
	// clang-format on

	template <typename T>
	inline constexpr bool has_runtime_isnormal =
#ifdef CCMATH_HAS_BUILTIN_ISNORMAL
		is_valid_builtin_type<T>;
#else
		false;
#endif

	template <typename T>
	constexpr auto isnormal_ct(T x) -> std::enable_if_t<has_constexpr_isnormal<T>, bool>
	{
		return __builtin_isnormal(x);
	}

	template <typename T>
	auto isnormal_rt(T x) -> std::enable_if_t<has_runtime_isnormal<T>, bool>
	{
		return __builtin_isnormal(x);
	}

} // namespace ccm::_internal::builtin

/// \endcond

#undef CCMATH_HAS_CONSTEXPR_BUILTIN_ISNORMAL
#undef CCMATH_HAS_BUILTIN_ISNORMAL

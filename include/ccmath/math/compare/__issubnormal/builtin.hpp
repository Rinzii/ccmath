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

/// CCMATH_HAS_CONSTEXPR_BUILTIN_ISSUBNORMAL
/// Defined when __builtin_issubnormal can be evaluated in a constant expression.
///
/// Compilers with Support:
/// - Clang 18.1+
/// - Apple Clang 17.0+
///
/// GCC and MSVC have no __builtin_issubnormal. Support is detected with __has_constexpr_builtin, so other
/// Clang-based compilers are found the same way.

#ifndef CCMATH_HAS_CONSTEXPR_BUILTIN_ISSUBNORMAL
	#if defined(__clang__) && defined(__has_constexpr_builtin)
		#if __has_constexpr_builtin(__builtin_issubnormal)
			#define CCMATH_HAS_CONSTEXPR_BUILTIN_ISSUBNORMAL
		#endif
	#endif
#endif

/// CCMATH_HAS_BUILTIN_ISSUBNORMAL
/// Defined when __builtin_issubnormal can be called at runtime without changing errno or the exception flags.
///
/// Compilers with Support:
/// - Clang 18.1+ on x86-64 with SSE2 and on AArch64
/// - Apple Clang 17.0+ on x86-64 with SSE2 and on AArch64
///
/// Clang lowers the builtin to llvm.is.fpclass, which never raises floating-point exceptions. The builtin still
/// reads its argument as a floating-point value. That read copies the bits exactly on the targets above, but an
/// x87 load raises FE_INVALID for a signaling NaN, so every other target uses the portable kernel.

#ifndef CCMATH_HAS_BUILTIN_ISSUBNORMAL
	#if defined(__clang__) && defined(__has_builtin) && ((defined(__x86_64__) && defined(__SSE2__)) || defined(__aarch64__))
		#if __has_builtin(__builtin_issubnormal)
			#define CCMATH_HAS_BUILTIN_ISSUBNORMAL
		#endif
	#endif
#endif

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::builtin
{

	// Deterministic mode turns platform-dependent builtins off, so it always uses the portable kernel.
	template <typename T>
	inline constexpr bool is_issubnormal_builtin_type = (std::is_same_v<T, float> || std::is_same_v<T, double>) && is_valid_platform_dependent_builtin_type<T>;

	template <typename T>
	inline constexpr bool has_constexpr_issubnormal =
#ifdef CCMATH_HAS_CONSTEXPR_BUILTIN_ISSUBNORMAL
		is_issubnormal_builtin_type<T>;
#else
		false;
#endif

	template <typename T>
	inline constexpr bool has_runtime_issubnormal =
#ifdef CCMATH_HAS_BUILTIN_ISSUBNORMAL
		is_issubnormal_builtin_type<T>;
#else
		false;
#endif

	// The argument is dependent, so the builtin is looked up only when a wrapper is instantiated, and the
	// enable_if allows that only where the builtin was detected.

	template <typename T>
	[[nodiscard]] constexpr auto issubnormal_ct(const T & x) noexcept -> std::enable_if_t<has_constexpr_issubnormal<T>, bool>
	{
		return __builtin_issubnormal(x);
	}

	template <typename T>
	[[nodiscard]] auto issubnormal_rt(const T & x) noexcept -> std::enable_if_t<has_runtime_issubnormal<T>, bool>
	{
		return __builtin_issubnormal(x);
	}

} // namespace ccm::_internal::builtin

/// \endcond

#undef CCMATH_HAS_CONSTEXPR_BUILTIN_ISSUBNORMAL
#undef CCMATH_HAS_BUILTIN_ISSUBNORMAL

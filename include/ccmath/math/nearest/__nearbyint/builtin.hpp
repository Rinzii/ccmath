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
#include "../../../__internal/predef/has_builtin.hpp"
#include "../../../__internal/support/always_false.hpp"

#include <type_traits>

/// CCMATH_HAS_CONSTEXPR_BUILTIN_NEARBYINT
/// Defined when __builtin_nearbyint can be evaluated in a constant expression.
///
/// Compilers with Support:

#ifndef CCMATH_HAS_CONSTEXPR_BUILTIN_NEARBYINT
	#if defined(__clang__) && defined(__has_constexpr_builtin)
		#if __has_constexpr_builtin(__builtin_nearbyint)
			#define CCMATH_HAS_CONSTEXPR_BUILTIN_NEARBYINT
		#endif
	#endif
#endif

/// CCMATH_HAS_BUILTIN_NEARBYINT
/// Defined when the compiler accepts __builtin_nearbyint.
///
/// Compilers with Support:
/// - GCC 5.1+
/// - Clang 3.5+
/// - Apple Clang 21.0+
/// - AMD AOCC 3.2+
/// - Intel DPC++/C++ 2021.1.2+
/// - NVIDIA HPC 22.7+
/// - EDG 6.5+ in GNU mode

#ifndef CCMATH_HAS_BUILTIN_NEARBYINT
	#if defined(__NVCOMPILER)
		#if (__NVCOMPILER_MAJOR__ > 22 || (__NVCOMPILER_MAJOR__ == 22 && __NVCOMPILER_MINOR__ >= 7))
			#define CCMATH_HAS_BUILTIN_NEARBYINT
		#endif
	#elif defined(__EDG__) && !defined(__clang__) && defined(__GNUC__)
		#if __EDG_VERSION__ >= 605
			#define CCMATH_HAS_BUILTIN_NEARBYINT
		#endif
	#elif defined(__clang__) && defined(__has_builtin)
		#if __has_builtin(__builtin_nearbyint)
			#define CCMATH_HAS_BUILTIN_NEARBYINT
		#endif
	#elif defined(__GNUC__) && !defined(__clang__)
		#if __GNUC__ >= 5
			#define CCMATH_HAS_BUILTIN_NEARBYINT
		#endif
	#endif
#endif

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::builtin
{

	// clang-format off
	template <typename T>
	inline constexpr bool has_constexpr_nearbyint =
#ifdef CCMATH_HAS_CONSTEXPR_BUILTIN_NEARBYINT
		is_valid_builtin_type<T>;
	#else
			false;
	#endif
	// clang-format on

	template <typename T>
	inline constexpr bool has_runtime_nearbyint =
#ifdef CCMATH_HAS_BUILTIN_NEARBYINT
		is_valid_builtin_type<T>;
#else
		false;
#endif

	template <typename T>
	constexpr auto nearbyint_ct(T x) -> std::enable_if_t<has_constexpr_nearbyint<T>, T>
	{
		if constexpr (std::is_same_v<T, float>)
		{
			return __builtin_nearbyintf(x);
		}
		else if constexpr (std::is_same_v<T, double>)
		{
			return __builtin_nearbyint(x);
		}
		else if constexpr (std::is_same_v<T, long double>)
		{
			return __builtin_nearbyintl(x);
		}
		else
		{
			static_assert(support::always_false<T>, "Unsupported type for nearbyint");
			return T{};
		}
	}

#if defined(__clang__) && CCM_HAS_BUILTIN(__builtin_elementwise_nearbyint)
	#define CCMATH_HAS_BUILTIN_ELEMENTWISE_NEARBYINT 1

	using Float32x2 = float __attribute__((ext_vector_type(2)));

	[[nodiscard]] inline Float32x2 elementwise_nearbyint_rt(Float32x2 x) noexcept
	{
		return __builtin_elementwise_nearbyint(x);
	}
#endif

	template <typename T>
	auto nearbyint_rt(T x) -> std::enable_if_t<has_runtime_nearbyint<T>, T>
	{
		if constexpr (std::is_same_v<T, float>)
		{
			return __builtin_nearbyintf(x);
		}
		else if constexpr (std::is_same_v<T, double>)
		{
			return __builtin_nearbyint(x);
		}
		else if constexpr (std::is_same_v<T, long double>)
		{
			return __builtin_nearbyintl(x);
		}
		else
		{
			static_assert(support::always_false<T>, "Unsupported type for nearbyint");
			return T{};
		}
	}

} // namespace ccm::_internal::builtin

/// \endcond

#undef CCMATH_HAS_CONSTEXPR_BUILTIN_NEARBYINT
#undef CCMATH_HAS_BUILTIN_NEARBYINT

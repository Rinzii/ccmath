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

#include "../../../__internal/config/arch/check_simd_support.hpp"
#include "../../../__internal/config/arch/targets/arm.hpp"
#include "../../../__internal/config/compiler.hpp"
#include "../../../__internal/config/type_support.hpp"
#include "../../../__internal/math/accel/builtins/builtin_helpers.hpp"
#include "../../../__internal/math/accel/simd.hpp"
#include "../../../__internal/predef/has_builtin.hpp"
#include "../../../__internal/support/always_false.hpp"

#include <type_traits>

#if defined(CCMATH_COMPILER_MSVC) && (defined(CCMATH_HAS_SIMD_NEON64) || defined(CCMATH_HAS_SIMD_FMA3)) && !defined(CCM_CONFIG_DISABLE_RUNTIME_BUILTIN_FMA)
	#define CCM_HAS_MSVC_FMA
#endif

// Checks if the cpu supports FMA instructions.
// This macro is allowed to be defined in the global namespace.
#if defined(CCM_HAS_MSVC_FMA) || defined(__ARM_FEATURE_FMA) || defined(__FMA__) || defined(__FP_FAST_FMA) || defined(__NVPTX__) || defined(__AMDGPU__) ||      \
	(defined(__riscv) && (__riscv_xlen == 64))
	#define CCMATH_TARGET_CPU_HAS_FMA
#endif

#if defined(CCM_CONFIG_DETERMINISTIC) && !defined(CCMATH_TARGET_CPU_HAS_FMA)
	#define CCMATH_TARGET_CPU_HAS_FMA
#endif

/// CCMATH_HAS_CONSTEXPR_BUILTIN_FMA
/// Defined when __builtin_fma can be evaluated in a constant expression.
///
/// Compilers with Support:
/// - GCC 5.1+

#ifndef CCMATH_HAS_CONSTEXPR_BUILTIN_FMA
	#if defined(__GNUC__) && !defined(__clang__) && !defined(__NVCOMPILER) && !defined(__EDG__) && __GNUC__ >= 5
		#define CCMATH_HAS_CONSTEXPR_BUILTIN_FMA
	#elif defined(__clang__) && defined(__has_constexpr_builtin)
		#if __has_constexpr_builtin(__builtin_fma)
			#define CCMATH_HAS_CONSTEXPR_BUILTIN_FMA
		#endif
	#endif
#endif

/// CCMATH_HAS_BUILTIN_FMA
/// Defined when the compiler accepts __builtin_fma.
///
/// Compilers with Support:
/// - GCC 5.1+
/// - Clang 3.5+
/// - Apple Clang 21.0+
/// - AMD AOCC 3.2+
/// - Intel DPC++/C++ 2021.1.2+
/// - NVIDIA HPC 22.7+
/// - EDG 6.5+ in GNU mode

#ifndef CCMATH_HAS_BUILTIN_FMA
	#ifdef __NVCOMPILER
		#if (__NVCOMPILER_MAJOR__ > 22 || (__NVCOMPILER_MAJOR__ == 22 && __NVCOMPILER_MINOR__ >= 7))
			#define CCMATH_HAS_BUILTIN_FMA
		#endif
	#elif defined(__EDG__) && !defined(__clang__) && defined(__GNUC__)
		#if __EDG_VERSION__ >= 605
			#define CCMATH_HAS_BUILTIN_FMA
		#endif
	#elif defined(__clang__) && defined(__has_builtin)
		#if __has_builtin(__builtin_fma)
			#define CCMATH_HAS_BUILTIN_FMA
		#endif
	#elif defined(__GNUC__) && !defined(__clang__)
		#if __GNUC__ >= 5
			#define CCMATH_HAS_BUILTIN_FMA
		#endif
	#endif
#endif

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::builtin
{

	// clang-format off
	template <typename T>
	inline constexpr bool has_constexpr_fma =
		#ifdef CCMATH_HAS_CONSTEXPR_BUILTIN_FMA
			is_valid_builtin_type<T>;
		#else
			false;
		#endif

	template <typename T>
	inline constexpr bool has_fma =
		#if CCM_HAS_BUILTIN(__builtin_fma) || CCM_HAS_BUILTIN(__builtin_fmaf) || CCM_HAS_BUILTIN(__builtin_fmal)
			is_valid_builtin_type<T>;
		#else
			false;
		#endif
	// clang-format on

	template <typename T>
	inline constexpr bool has_runtime_fma =
#if defined(CCM_HAS_MSVC_FMA) || defined(CCMATH_HAS_BUILTIN_FMA)
		is_valid_builtin_type<T>;
#else
		false;
#endif

	inline constexpr bool target_cpu_has_fma =
#ifdef CCMATH_TARGET_CPU_HAS_FMA
		true
#else
		false
#endif
		;

	inline constexpr bool runtime_builtin_fma_enabled =
#ifdef CCM_CONFIG_DISABLE_RUNTIME_BUILTIN_FMA
		false
#else
		true
#endif
		;

	inline constexpr bool has_fma3 =
#ifdef CCMATH_HAS_SIMD_FMA3
		true
#else
		false
#endif
		;

	inline constexpr bool runtime_builtin_fma_validated_target =
		(platform::current_compiler == platform::compiler::eAppleClang || platform::current_compiler == platform::compiler::eClang ||
		 platform::current_compiler == platform::compiler::eClangCL || platform::current_compiler == platform::compiler::eGCC ||
		 platform::current_compiler == platform::compiler::eMSVC)
#ifndef CCM_TARGET_ARCH_AARCH64
		&& has_fma3
#endif
		;

	template <typename T>
	inline constexpr bool runtime_builtin_fma_long_double_supported =
#ifdef CCM_TYPES_LONG_DOUBLE_IS_FLOAT64
		true
#else
		!std::is_same_v<T, long double>
#endif
		;

	template <typename T>
	inline constexpr bool runtime_builtin_fma_trusted =
		runtime_builtin_fma_enabled && has_runtime_fma<T> && runtime_builtin_fma_validated_target && runtime_builtin_fma_long_double_supported<T>;

	template <typename T>
	constexpr auto fma_ct(T x, T y, T z) -> std::enable_if_t<has_constexpr_fma<T>, T>
	{
		if constexpr (std::is_same_v<T, float>)
		{
			return __builtin_fmaf(x, y, z);
		}
		else if constexpr (std::is_same_v<T, double>)
		{
			return __builtin_fma(x, y, z);
		}
		else if constexpr (std::is_same_v<T, long double>)
		{
			return __builtin_fmal(x, y, z);
		}
		else
		{
			static_assert(support::always_false<T>, "Unsupported type for fma");
			return T{};
		}
	}

	template <typename T>
	auto fma_rt(T x, T y, T z) -> std::enable_if_t<has_runtime_fma<T>, T>
	{
		if constexpr (runtime_builtin_fma_enabled && rt::SimdMath<T>::has_fma)
		{
			return rt::SimdMath<T>::fmadd(rt::simd_input(x), rt::simd_input(y), rt::simd_input(z));
		}
		else if constexpr (std::is_same_v<T, float>)
		{
			return __builtin_fmaf(x, y, z);
		}
		else if constexpr (std::is_same_v<T, double>)
		{
			return __builtin_fma(x, y, z);
		}
		else if constexpr (std::is_same_v<T, long double>)
		{
			return __builtin_fmal(x, y, z);
		}
		else
		{
			static_assert(support::always_false<T>, "Unsupported type for fma");
			return T{};
		}
	}

} // namespace ccm::_internal::builtin

/// \endcond

#undef CCMATH_HAS_CONSTEXPR_BUILTIN_FMA
#undef CCMATH_HAS_BUILTIN_FMA

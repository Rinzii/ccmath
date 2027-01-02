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

#include "../../config/abi.hpp"
#include "../../config/arch/check_scalar_support.hpp"
#include "../../config/arch/cpu_features.hpp"
#include "../../cpp/type_traits.hpp"
#include "../../support/fp/fp_bits.hpp"

#ifdef CCMATH_HAS_SCALAR_NEON64
	#include "scalar/neon.hpp"
#elif defined(CCMATH_HAS_SCALAR_SSE2)
	#include "scalar/sse2.hpp"
#endif

CCM_BEGIN_INTERNAL_NAMESPACE

	namespace rt
	{
		struct NoScalarIntrinsics
		{
			static constexpr bool has_fma				  = false;
			static constexpr bool has_native_rounding	  = false;
			static constexpr bool available				  = false;
			static constexpr bool use_rounding_intrinsics = false;
		};

		template <typename T>
		using scalar_value_t = cpp::conditional_t<support::fp::get_fp_type<T>() == support::fp::FPType::eBinary64, double, T>;

		template <typename T>
		[[nodiscard]] constexpr scalar_value_t<T> scalar_input(T value) noexcept
		{
			return static_cast<scalar_value_t<T>>(value);
		}

#ifdef CCMATH_HAS_SCALAR_SIMD
		template <typename T>
	#if defined(CCMATH_HAS_SCALAR_SSE2)
		using NativeScalarMath = Sse2Math<T>;
	#else
		using NativeScalarMath = NeonMath<T>;
	#endif

		template <typename T>
		using ScalarMath = cpp::conditional_t<cpp::is_same_v<scalar_value_t<T>, float> || cpp::is_same_v<scalar_value_t<T>, double>,
											  NativeScalarMath<scalar_value_t<T>>, NoScalarIntrinsics>;
#else

		// Keep optional members dependent on T for older Clang versions.
		template <typename T>
		struct ScalarMath : NoScalarIntrinsics
		{};
#endif

#ifdef CCMATH_USE_FUSED_MULTIPLY_ADD
		inline constexpr bool use_fused_multiply_add = true;
#else
		inline constexpr bool use_fused_multiply_add = false;
#endif

		template <typename T>
		inline constexpr bool has_native_fma = use_fused_multiply_add && ScalarMath<T>::has_fma;
	} // namespace rt

CCM_END_INTERNAL_NAMESPACE

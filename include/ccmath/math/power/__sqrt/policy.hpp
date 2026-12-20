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
#include "builtin.hpp"

#if defined(CCMATH_HAS_SIMD_NEON64) && defined(CCMATH_HAS_BUILTIN_ELEMENTWISE_SQRT)
	#define CCMATH_NEON_ELEMENTWISE_SQRT 1
#else
	#include "../../../__internal/math/accel/simd.hpp"
#endif

#include "../../../__internal/predef/unlikely.hpp"
#include "../../../__internal/support/fenv/fenv_support.hpp"
#include "../../../__internal/support/fp/fp_bits.hpp"
#include "../../../__internal/support/fp/range_result.hpp"
#include "kernel.hpp"

#include <cerrno>
#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T>
#ifdef CCMATH_NEON_ELEMENTWISE_SQRT
	inline constexpr bool has_simd_sqrt = std::is_same_v<T, float> || support::fp::get_fp_type<T>() == support::fp::FPType::eBinary64;
#else
	inline constexpr bool has_simd_sqrt = SimdMath<T>::available;
#endif

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	T sqrt_rt(T num)
	{
		if constexpr (has_simd_sqrt<T>)
		{
			const support::fp::FPBits<T> bits(num);
			if (CCM_UNLIKELY(bits.is_neg() && !bits.is_zero() && !bits.is_nan()))
			{
				support::fenv::set_errno_if_required(EDOM);
			}

#ifdef CCMATH_NEON_ELEMENTWISE_SQRT
			return builtin::elementwise_sqrt_rt(num);
#else
			return SimdMath<T>::sqrt(simd_input(num));
#endif
		}
		else if constexpr (builtin::has_runtime_sqrt<T>)
		{
			return support::fp::deterministic_result(builtin::sqrt_rt(num), num);
		}
		else
		{
			return gen::sqrt_gen<T>(num);
		}
	}

} // namespace ccm::_internal::rt

#undef CCMATH_NEON_ELEMENTWISE_SQRT

/// \endcond

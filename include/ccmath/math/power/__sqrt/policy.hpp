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

#include "ccmath/__internal/config/arch/check_arch_support.hpp"
#include "ccmath/__internal/config/arch/check_simd_support.hpp"
#include "ccmath/__internal/config/compiler.hpp"
#include "ccmath/__internal/predef/unlikely.hpp"
#include "ccmath/__internal/support/fenv/fenv_support.hpp"
#include "ccmath/__internal/support/fp/fp_bits.hpp"
#include "ccmath/math/power/__sqrt/builtin.hpp"
#include "ccmath/math/power/__sqrt/kernel.hpp"

#include <cerrno>
#include <type_traits>

#if defined(CCMATH_HAS_SIMD_SSE2)
	#include <emmintrin.h>
#elif defined(CCMATH_HAS_SIMD_NEON) && defined(CCM_TARGET_ARCH_AARCH64)
	#if defined(CCMATH_COMPILER_MSVC)
		#include <arm64_neon.h>
	#else
		#include <arm_neon.h>
	#endif
#endif

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

#if defined(CCMATH_HAS_SIMD_SSE2) || (defined(CCMATH_HAS_SIMD_NEON) && defined(CCM_TARGET_ARCH_AARCH64))
	template <typename T>
	inline constexpr bool has_simd_sqrt =
		support::fp::get_fp_type<T>() == support::fp::FPType::eBinary32 || support::fp::get_fp_type<T>() == support::fp::FPType::eBinary64;
#else
	template <typename T>
	inline constexpr bool has_simd_sqrt = false;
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

#if defined(CCMATH_HAS_SIMD_SSE2)
			if constexpr (std::is_same_v<T, float>)
			{
				return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(num)));
			}
			else
			{
				const auto value = _mm_set_sd(static_cast<double>(num));
				return _mm_cvtsd_f64(_mm_sqrt_sd(value, value));
			}
#elif defined(CCMATH_HAS_SIMD_NEON) && defined(CCM_TARGET_ARCH_AARCH64)
			if constexpr (std::is_same_v<T, float>)
			{
				return vget_lane_f32(vsqrt_f32(vdup_n_f32(num)), 0);
			}
			else
			{
				return vget_lane_f64(vsqrt_f64(vdup_n_f64(static_cast<double>(num))), 0);
			}
#endif
		}
		else if constexpr (builtin::has_runtime_sqrt<T>)
		{
			return builtin::sqrt_rt(num);
		}
		else
		{
			return gen::sqrt_gen<T>(num);
		}
	}

} // namespace ccm::_internal::rt

/// \endcond

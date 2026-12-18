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

#include "../../../__internal/config/arch/targets/x86.hpp"
#include "../../../__internal/config/compiler/gcc.hpp"
#include "../../../__internal/math/accel/simd.hpp"
#include "../../../__internal/support/fenv/rounding_mode.hpp"
#include "../../../__internal/support/fp/directional_rounding_utils.hpp"
#include "builtin.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	[[nodiscard]] T rint_rt(T num) noexcept
	{
#if defined(CCMATH_COMPILER_GCC) && defined(CCM_TARGET_ARCH_X86) && !defined(__SSE4_1__)
		// GCC expands rint inline here and assumes round to nearest.
		constexpr bool use_fallback_builtin = false;
#elif defined(CCMATH_COMPILER_GCC)
		constexpr bool use_fallback_builtin = !SimdMath<T>::available && std::is_same_v<T, float>;
#else
		constexpr bool use_fallback_builtin = !SimdMath<T>::available;
#endif

		if constexpr (builtin::has_runtime_rint<T> && (SimdMath<T>::has_native_rounding || use_fallback_builtin))
		{
			return support::fp::round_in_current_mode<builtin::rint_rt<T>>(num);
		}
		else if constexpr (SimdMath<T>::available)
		{
			return support::fp::round_in_current_mode<SimdMath<T>::rint>(simd_input(num));
		}
		else
		{
			return support::fp::directional_round(num, support::fenv::get_rounding_mode());
		}
	}

} // namespace ccm::_internal::rt

/// \endcond

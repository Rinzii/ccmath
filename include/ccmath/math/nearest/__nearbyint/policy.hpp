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

#include "../../../__internal/math/accel/simd.hpp"
#include "../../../__internal/support/fenv/rounding_mode.hpp"
#include "../../../__internal/support/fp/directional_rounding_utils.hpp"
#include "../../../__internal/support/fp/fp_bits.hpp"
#include "builtin.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	[[nodiscard]] T nearbyint_rt(T num) noexcept
	{
#ifdef _WIN32
		// The UCRT function returns a signaling NaN unchanged.
		constexpr bool use_builtin = false;
#else
		constexpr bool use_builtin = support::fp::get_fp_type<T>() != support::fp::FPType::eBinary80;
#endif

		if constexpr (builtin::has_runtime_nearbyint<T> && use_builtin)
		{
			return support::fp::round_in_current_mode<builtin::nearbyint_rt<T>>(num);
		}
		else if constexpr (SimdMath<T>::has_native_rounding)
		{
			return support::fp::round_in_current_mode<SimdMath<T>::nearbyint>(simd_input(num));
		}
		else
		{
			return support::fp::directional_round(num, support::fenv::get_rounding_mode());
		}
	}

} // namespace ccm::_internal::rt

/// \endcond

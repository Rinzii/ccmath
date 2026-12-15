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
#include "../../../__internal/support/fp/directional_rounding_utils.hpp"
#include "builtin.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	[[nodiscard]] T round_rt(T num) noexcept
	{
		if constexpr (SimdMath<T>::use_rounding_intrinsics)
		{
			return SimdMath<T>::round(simd_input(num));
		}
		else if constexpr (SimdMath<T>::available && builtin::has_runtime_round<T>)
		{
			return builtin::round_rt(num);
		}
		else
		{
			return support::fp::directional_round(num, support::fp::rounding_mode::eToNearestFromZero);
		}
	}

} // namespace ccm::_internal::rt

/// \endcond

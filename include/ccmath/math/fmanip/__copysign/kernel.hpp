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

#include "../../../__internal/support/fp/fp_bits.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::gen
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T copysign_gen(T mag, T sgn) noexcept
	{
		support::fp::FPBits<T> bits(mag);
		bits.set_sign(support::fp::FPBits<T>{sgn}.sign());
		return bits.get_val();
	}

} // namespace ccm::_internal::gen

/// \endcond

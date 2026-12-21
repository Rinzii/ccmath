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
	constexpr bool isnan_gen(T num) noexcept
	{
		using FPBits_t = typename support::fp::FPBits<T>;
		const FPBits_t num_bits(num);
		return num_bits.is_nan();
	}

} // namespace ccm::_internal::gen

/// \endcond

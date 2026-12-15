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
#include "builtin.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::gen
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr bool signbit_gen(T num) noexcept
	{
		if constexpr (builtin::has_constexpr_signbit<T>)
		{
			return builtin::signbit_ct(num);
		}
		else
		{
			// Check for the sign of +0.0 and -0.0 with bit_cast
			return support::fp::FPBits<T>(num).is_neg();
		}
	}

} // namespace ccm::_internal::gen

/// \endcond

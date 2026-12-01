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

#include "ccmath/__internal/support/bits.hpp"
#include "ccmath/__internal/support/floating_point_traits.hpp"
#include "ccmath/math/compare/__isnan/kernel.hpp"
#include "ccmath/math/compare/__signbit/builtin.hpp"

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
			if (num == static_cast<T>(0) || isnan_gen(num))
			{
				const auto bits = support::bit_cast<support::float_bits_t<T>>(num);
				return (bits & support::sign_mask_v<T>) != 0;
			}

			return num < static_cast<T>(0);
		}
	}

} // namespace ccm::_internal::gen

/// \endcond

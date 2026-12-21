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
#include "kernel.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	[[nodiscard]] T expm1_rt(T num) noexcept
	{
		// TODO(IanP): Improve double accuracy before adding the FE_TONEAREST guard.
		if constexpr (builtin::has_runtime_expm1<T>)
		{
			const support::fp::FPBits<T> bits(num);
			if (bits.is_inf() && bits.is_neg())
			{
				return T{-1};
			}

			return builtin::expm1_rt(num);
		}
		else
		{
			return gen::expm1_gen(num);
		}
	}

} // namespace ccm::_internal::rt

/// \endcond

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

#include "ccmath/__internal/math/policy/type_split.hpp"
#include "ccmath/__internal/support/fp/fp_bits.hpp"
#include "ccmath/math/expo/__expm1/builtin.hpp"
#include "ccmath/math/expo/__expm1/expm1_impl.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	[[nodiscard]] inline T expm1_rt(T num) noexcept
	{
		// TODO(IanP): add the FE_TONEAREST guard the other expo runtime headers use once the generic
		// expm1 double kernel meets the accuracy contract. It is not accurate enough yet, so routing
		// directed rounding to it would regress expm1 below the libm builtin used here in every mode.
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
			const auto scalar = [](T value)
			{
				return detail::dispatch_float_double(value, _internal::expm1_float, _internal::expm1_double);
			};
			return scalar(num);
		}
	}

} // namespace ccm::_internal::rt

/// \endcond

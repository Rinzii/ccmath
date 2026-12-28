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

#include "../../../__internal/math/accel/scalar.hpp"
#include "../../../__internal/predef/unlikely.hpp"
#include "../../../__internal/support/fp/fp_bits.hpp"
#include "kernel.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	[[nodiscard]] T fdim_rt(T x, T y) noexcept
	{
		using Bits				 = support::fp::FPBits<T>;
		constexpr int top_binade = Bits::max_biased_exponent - 1;
		if (CCM_UNLIKELY(Bits{x}.get_biased_exponent() >= top_binade || Bits{y}.get_biased_exponent() >= top_binade))
		{
			return gen::fdim(x, y);
		}

		if constexpr (ScalarMath<T>::available)
		{
			if (use_native_math())
			{
				return ScalarMath<T>::positive_difference(scalar_input(x), scalar_input(y));
			}
		}

		return x > y ? x - y : T{0};
	}

} // namespace ccm::_internal::rt

/// \endcond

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

#include "../../../__internal/config/abi.hpp"
#include "../../../__internal/cpp/type_traits.hpp"
#include "../../../__internal/math/accel/scalar.hpp"
#include "../../../__internal/predef/unlikely.hpp"
#include "../../../__internal/support/fp/fp_bits.hpp"
#include "kernel.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace rt
	{
		template <typename T, cpp::enable_if_floating_point_t<T> = true>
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
	} // namespace rt

CCM_END_INTERNAL_NAMESPACE

/// \endcond

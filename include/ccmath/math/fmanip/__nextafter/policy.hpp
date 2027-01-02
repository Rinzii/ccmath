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
#include "../../../__internal/support/fp/fp_bits.hpp"
#include "kernel.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace rt
	{
		template <bool ReportRange = true, typename T, cpp::enable_if_floating_point_t<T> = true>
		[[nodiscard]] T nextafter_rt(T x, T y) noexcept
		{
			if constexpr (ScalarMath<T>::available)
			{
				using Bits = support::fp::FPBits<T>;
				const Bits bits(x);
				const auto magnitude = bits.abs().uintval();
				if (magnitude > Bits::min_normal().uintval() && magnitude < Bits::max_normal().uintval() && !Bits{y}.is_nan() && use_native_math())
				{
					const int step = (x < y) == bits.is_pos() ? 1 : -1;
					return x == y ? y : ScalarMath<T>::template add_bits<0>(scalar_input(x), step);
				}
			}

			return gen::nextafter_gen<ReportRange>(x, y);
		}
	} // namespace rt

CCM_END_INTERNAL_NAMESPACE

/// \endcond

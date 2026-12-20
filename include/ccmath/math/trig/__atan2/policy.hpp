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

#include "../../../__internal/math/policy/type_split.hpp"
#include "../../../__internal/math/trig/inv_trig_impl.hpp"
#include "../../../__internal/support/fp/range_result.hpp"
#include "builtin.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	[[nodiscard]] T atan2_rt(T y, T x) noexcept
	{
		if constexpr (builtin::has_runtime_atan2<T>)
		{
			return builtin::atan2_rt(y, x);
		}
		else
		{
			if constexpr (std::is_same_v<T, long double>)
			{
				if (support::fp::is_deterministic_nan(y) || support::fp::is_deterministic_nan(x))
				{
					return support::fp::nan_from_inputs(y, x);
				}
			}

			const auto scalar = [](T yv, T xv)
			{
				return detail::dispatch_float_double(
					yv,
					[&](float yf)
					{
						return impl::atan2_float(yf, static_cast<float>(xv));
					},
					[&](double yd)
					{
						return impl::atan2_double(yd, static_cast<double>(xv));
					});
			};
			return scalar(y, x);
		}
	}

} // namespace ccm::_internal::rt

/// \endcond

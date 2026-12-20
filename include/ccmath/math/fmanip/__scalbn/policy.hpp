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

#include "../../../__internal/math/fmanip/ldexp_impl.hpp"
#include "../../../__internal/math/policy/type_split.hpp"
#include "../../../__internal/support/fp/range_result.hpp"
#include "builtin.hpp"
#include "scalbn_double_impl.hpp"
#include "scalbn_float_impl.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	[[nodiscard]] T scalbn_rt(T num, int exp) noexcept
	{
		if (impl::try_scale_normal(num, exp))
		{
			return num;
		}

		if constexpr (builtin::has_runtime_scalbn<T>)
		{
			return builtin::scalbn_rt(num, exp);
		}
		else if constexpr (std::is_same_v<T, long double> || support::fp::deterministic_math)
		{
			return _internal::impl::ldexp_impl(num, exp);
		}
		else
		{
			return detail::dispatch_float_double(
				num,
				[&](float value)
				{
					return scalbn_float(value, exp);
				},
				[&](double value)
				{
					return scalbn_double(value, exp);
				});
		}
	}

} // namespace ccm::_internal::rt

/// \endcond

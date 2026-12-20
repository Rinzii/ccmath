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

#include "../../../__internal/support/fp/range_result.hpp"
#include "hypot_impl.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::gen
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T hypot_gen(T x, T y) noexcept
	{
		if constexpr (std::is_same_v<T, float>)
		{
			return _internal::impl::hypot_impl(x, y);
		} // NOLINT(bugprone-branch-clone)
		else if constexpr (std::is_same_v<T, double>)
		{
			return _internal::impl::hypot_impl(x, y);
		}
		else
		{
			if (support::fp::is_deterministic_nan(x) || support::fp::is_deterministic_nan(y))
			{
				return _internal::impl::hypot_impl(x, y);
			}

			return static_cast<T>(_internal::impl::hypot_impl(static_cast<double>(x), static_cast<double>(y)));
		}
	}

} // namespace ccm::_internal::gen

/// \endcond

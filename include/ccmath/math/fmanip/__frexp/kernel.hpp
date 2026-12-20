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

#include "../../../__internal/math/fmanip/frexp_impl.hpp"
#include "../../../__internal/support/fp/range_result.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::gen
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T frexp_gen(T x, int & exp)
	{
		if constexpr (std::is_same_v<T, float>)
		{
			return _internal::impl::frexp_impl(x, exp);
		} // NOLINT(bugprone-branch-clone)
		else if constexpr (std::is_same_v<T, double> || support::fp::deterministic_math)
		{
			return _internal::impl::frexp_impl(x, exp);
		}
		else
		{
			return static_cast<T>(_internal::impl::frexp_impl(static_cast<double>(x), exp));
		}
	}

} // namespace ccm::_internal::gen

/// \endcond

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

#include "ccmath/math/fmanip/__modf/modf_impl.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::gen
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T modf_gen(T x, T * iptr) noexcept
	{
		if constexpr (std::is_same_v<T, float>)
		{
			return impl::modf_impl(x, iptr);
		} // NOLINT(bugprone-branch-clone)
		else if constexpr (std::is_same_v<T, double>)
		{
			return impl::modf_impl(x, iptr);
		}
		else
		{
			double integer_part{};
			const double fractional = impl::modf_impl(static_cast<double>(x), &integer_part);
			*iptr					= static_cast<T>(integer_part);
			return static_cast<T>(fractional);
		}
	}

} // namespace ccm::_internal::gen

/// \endcond

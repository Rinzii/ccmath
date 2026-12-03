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

#include "ccmath/math/basic/__remquo/remquo_double_impl.hpp"
#include "ccmath/math/basic/__remquo/remquo_float_impl.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::gen
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T remquo_gen(T x, T y, int * quo)
	{
		if constexpr (std::is_same_v<T, float>)
		{
			return remquo_float(x, y, quo);
		}
		else
		{
			// long double delegates to the double kernel.
			return static_cast<T>(remquo_double(static_cast<double>(x), static_cast<double>(y), quo));
		}
	}

} // namespace ccm::_internal::gen

/// \endcond

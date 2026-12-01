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

#include "ccmath/math/expo/__log1p/log1p_impl.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::gen
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T log1p_gen(T num) noexcept
	{
		if constexpr (std::is_same_v<T, float>)
		{
			return _internal::log1p_float(num);
		}
		else if constexpr (std::is_same_v<T, double>)
		{
			return _internal::log1p_double(num);
		}
		else
		{
			return static_cast<T>(_internal::log1p_double(static_cast<double>(num)));
		}
	}

} // namespace ccm::_internal::gen

/// \endcond

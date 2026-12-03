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

#include "ccmath/__internal/math/expo/exp2_float_impl.hpp"
#include "ccmath/math/expo/__exp2/exp2_double_impl.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::gen
{

	// TODO(IanP): Wire internal poly_approx_* kernels here instead of delegating to exp2_*_impl.
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T exp2_gen(T num) noexcept // NOLINT(bugprone-exception-escape)
	{
		if constexpr (std::is_same_v<T, float>)
		{
			return _internal::exp2_float(num);
		}
		else if constexpr (std::is_same_v<T, double>)
		{
			return _internal::exp2_double(num);
		}
		else
		{
			return static_cast<T>(_internal::exp2_double(static_cast<double>(num)));
		}
	}

} // namespace ccm::_internal::gen

/// \endcond

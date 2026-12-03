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

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt::detail
{

	template <typename T, typename FloatFn, typename DoubleFn>
	[[nodiscard]] auto dispatch_float_double(T value, FloatFn float_fn, DoubleFn double_fn)
	{
		if constexpr (std::is_same_v<T, float>)
		{
			return float_fn(value);
		}
		else if constexpr (std::is_same_v<T, double>)
		{
			return double_fn(value);
		}
		else
		{
			return static_cast<T>(double_fn(static_cast<double>(value)));
		}
	}

	template <typename T, typename FloatFn, typename DoubleFn, typename LongDoubleFn = void>
	[[nodiscard]] auto dispatch_float_double(T value, FloatFn float_fn, DoubleFn double_fn, LongDoubleFn long_double_fn)
		-> std::enable_if_t<!std::is_same_v<LongDoubleFn, void>, decltype(long_double_fn(value))>
	{
		if constexpr (std::is_same_v<T, float>)
		{
			return float_fn(value);
		}
		else if constexpr (std::is_same_v<T, double>)
		{
			return double_fn(value);
		}
		else
		{
			return long_double_fn(value);
		}
	}

} // namespace ccm::_internal::rt::detail

/// \endcond

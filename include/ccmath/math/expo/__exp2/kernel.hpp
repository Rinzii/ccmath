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

#include "../../../__internal/math/expo/exp2_double_impl.hpp"
#include "../../../__internal/math/expo/exp2_float_impl.hpp"
#include "../../../__internal/math/expo/extended.hpp"

#include <limits>
#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::gen
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T exp2_gen(T num) noexcept // NOLINT(bugprone-exception-escape)
	{
		if constexpr (std::is_same_v<T, float>)
		{
			return _internal::impl::exp2_float_impl(num);
		}
		else if constexpr (std::is_same_v<T, double>)
		{
			return _internal::impl::exp2_double_impl(num);
		}
		else if constexpr (std::numeric_limits<T>::digits > std::numeric_limits<double>::digits)
		{
			return _internal::impl::extended::exponential<_internal::impl::extended::Exponential::binary>(num);
		}
		else
		{
			return static_cast<T>(_internal::impl::exp2_double_impl(static_cast<double>(num)));
		}
	}

} // namespace ccm::_internal::gen

/// \endcond

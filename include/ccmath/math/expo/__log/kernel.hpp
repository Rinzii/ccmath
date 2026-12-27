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

#include "../../../__internal/math/expo/log_double_impl.hpp"
#include "../../../__internal/math/expo/log_float_impl.hpp"
#include "../../../__internal/math/expo/long_double_impl.hpp"

#include <limits>
#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::gen
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T log_gen(T num) noexcept
	{
		if constexpr (std::is_same_v<T, float>)
		{
			return _internal::log_float(num);
		}
		else if constexpr (std::is_same_v<T, double>)
		{
			return _internal::log_double(num);
		}
		else if constexpr (_internal::impl::extended::digits > std::numeric_limits<double>::digits)
		{
			return _internal::impl::extended::log_impl(num, _internal::impl::extended::LogBase::natural);
		}
		else
		{
			return static_cast<T>(_internal::log_double(static_cast<double>(num)));
		}
	}

} // namespace ccm::_internal::gen

/// \endcond

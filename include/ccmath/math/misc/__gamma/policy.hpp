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

#include "../../../__internal/math/policy/type_split.hpp"
#include "../../../__internal/support/fp/fp_bits.hpp"
#include "builtin.hpp"
#include "gamma_impl.hpp"
#include "system.hpp" // IWYU pragma: keep

#include <limits>
#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	[[nodiscard]] T gamma_rt(T num) noexcept
	{
#if defined(_WIN32) || defined(CCM_CONFIG_SYSTEM_MATH)
		if constexpr (std::is_same_v<T, float>)
		{
			if (support::fp::FPBits<T>{num}.is_neg())
			{
				return _internal::gamma_float(num);
			}
		}
#endif

#ifdef CCM_CONFIG_SYSTEM_MATH
		return detail::sys::gamma_call(num);
#else
		if constexpr (builtin::has_runtime_gamma<T>)
		{
			return builtin::gamma_rt(num);
		}
		else if constexpr (std::numeric_limits<T>::digits > std::numeric_limits<double>::digits)
		{
			return _internal::gamma_wide(num);
		}
		else
		{
			const auto scalar = [](T value)
			{
				return detail::dispatch_float_double(value, _internal::gamma_float, _internal::gamma_double);
			};
			return scalar(num);
		}
#endif
	}

} // namespace ccm::_internal::rt

/// \endcond

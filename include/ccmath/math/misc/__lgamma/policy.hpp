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
#include "lgamma_impl.hpp"
#include "system.hpp" // IWYU pragma: keep

#include <limits>
#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	[[nodiscard]] T lgamma_rt(T num) noexcept
	{
#ifdef CCM_CONFIG_SYSTEM_MATH
		return detail::sys::lgamma_call(num);
#else
		if constexpr (builtin::has_runtime_lgamma<T>)
		{
			if constexpr (std::numeric_limits<T>::digits == std::numeric_limits<double>::digits)
			{
				if (support::fp::FPBits<T>(num).is_neg())
				{
					return static_cast<T>(_internal::lgamma_double(static_cast<double>(num)));
				}
			}

			return builtin::lgamma_rt(num);
		}
		else
		{
			return detail::dispatch_float_double(num, _internal::lgamma_float, _internal::lgamma_double);
		}
#endif
	}

} // namespace ccm::_internal::rt

/// \endcond

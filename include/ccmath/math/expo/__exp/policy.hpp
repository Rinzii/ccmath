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

#include "../../../__internal/math/expo/exp_double_impl.hpp"
#include "../../../__internal/math/expo/exp_float_impl.hpp"
#include "../../../__internal/math/policy/type_split.hpp"
#include "../../../__internal/predef/unlikely.hpp"
#include "../../../__internal/support/fenv/rounding_mode.hpp"
#include "builtin.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	[[nodiscard]] T exp_rt(T num) noexcept
	{
		const auto scalar = [](T value)
		{
			return detail::dispatch_float_double(value, impl::exp_float_impl, impl::exp_double_impl);
		};

		if constexpr (builtin::has_runtime_exp<T>)
		{
			// The builtin may call libm, which can misround in directed modes.
			if (CCM_UNLIKELY(!support::fenv::rounding_mode_is_round_to_nearest()))
			{
				return scalar(num);
			}

			return builtin::exp_rt(num);
		}
		else
		{
			return scalar(num);
		}
	}

} // namespace ccm::_internal::rt

/// \endcond

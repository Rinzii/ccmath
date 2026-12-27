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

#include "../../../__internal/predef/unlikely.hpp"
#include "../../../__internal/support/fenv/rounding_mode.hpp"
#include "builtin.hpp"
#include "kernel.hpp"
#include "system.hpp" // IWYU pragma: keep

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	[[nodiscard]] T log10_rt(T num) noexcept
	{
#ifdef CCM_CONFIG_SYSTEM_MATH
		// libm can misround in directed modes.
		if (CCM_UNLIKELY(!support::fenv::rounding_mode_is_round_to_nearest()))
		{
			return gen::log10_gen(num);
		}

		return detail::sys::log10_call(num);
#else
		if constexpr (builtin::has_runtime_log10<T>)
		{
			// The builtin may call libm.
			if (CCM_UNLIKELY(!support::fenv::rounding_mode_is_round_to_nearest()))
			{
				return gen::log10_gen(num);
			}

			return builtin::log10_rt(num);
		}
		else
		{
			return gen::log10_gen(num);
		}
#endif
	}

} // namespace ccm::_internal::rt

/// \endcond

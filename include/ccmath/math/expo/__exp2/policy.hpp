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
#include "ccmath/__internal/math/policy/type_split.hpp"
#include "ccmath/__internal/predef/unlikely.hpp"
#include "ccmath/__internal/support/fenv/rounding_mode.hpp"
#include "ccmath/math/expo/__exp2/builtin.hpp"
#include "ccmath/math/expo/__exp2/exp2_double_impl.hpp"
#include "ccmath/math/expo/__exp2/system.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	[[nodiscard]] inline T exp2_rt(T num) noexcept
	{
		const auto scalar = [](T value)
		{
			return detail::dispatch_float_double(value, _internal::exp2_float, _internal::exp2_double);
		};
#if defined(CCM_CONFIG_SYSTEM_MATH)
		// The system libm is not correctly rounded outside round to nearest, so use the generic kernel there.
		if (CCM_UNLIKELY(support::fenv::get_rounding_mode() != CCM_FE_TONEAREST))
		{
			return scalar(num);
		}

		return detail::sys::exp2_call(num);
#else
		if constexpr (builtin::has_runtime_exp2<T>)
		{
			// The runtime builtin lowers to libm, which is not correctly rounded outside round to
			// nearest. Outside FE_TONEAREST use the generic kernel instead.
			if (CCM_UNLIKELY(support::fenv::get_rounding_mode() != CCM_FE_TONEAREST))
			{
				return scalar(num);
			}

			return builtin::exp2_rt(num);
		}
		else
		{
			return scalar(num);
		}
#endif
	}

} // namespace ccm::_internal::rt

/// \endcond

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

#include "ccmath/__internal/math/policy/type_split.hpp"
#include "ccmath/math/expo/__log2/builtin.hpp"
#include "ccmath/math/expo/__log2/log2_double_impl.hpp"
#include "ccmath/math/expo/__log2/log2_float_impl.hpp"
#include "ccmath/math/expo/__log2/system.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	[[nodiscard]] inline T log2_rt(T num) noexcept
	{
		const auto scalar = [](T value)
		{
			return detail::dispatch_float_double(value, _internal::log2_float, _internal::log2_double);
		};
#if defined(CCM_CONFIG_SYSTEM_MATH)
		// The system libm is not correctly rounded outside round to nearest, so use the generic kernel there.
		if (CCM_UNLIKELY(support::fenv::get_rounding_mode() != CCM_FE_TONEAREST))
		{
			return scalar(num);
		}

		return detail::sys::log2_call(num);
#else
		if constexpr (builtin::has_runtime_log2<T>)
		{
			// The runtime builtin lowers to libm, which is not correctly rounded outside round to
			// nearest. Outside FE_TONEAREST use the generic kernel instead.
			if (CCM_UNLIKELY(support::fenv::get_rounding_mode() != CCM_FE_TONEAREST))
			{
				return scalar(num);
			}

			return builtin::log2_rt(num);
		}
		else
		{
			return scalar(num);
		}
#endif
	}

} // namespace ccm::_internal::rt

/// \endcond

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

#include "../../../__internal/math/trig/sincos_double_impl.hpp"
#include "builtin.hpp"
#include "kernel.hpp"
#include "system.hpp" // IWYU pragma: keep

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	[[nodiscard]] T cos_rt(T num) noexcept
	{
#ifdef CCM_CONFIG_SYSTEM_MATH
		return detail::sys::cos_call(num);
#else
		if constexpr (builtin::has_runtime_cos<T>)
		{
			if (impl::sincos_double_detail::use_builtin_sincos<T>())
			{
				return builtin::cos_rt(num);
			}
		}

		return gen::cos_gen(num);
#endif
	}

} // namespace ccm::_internal::rt

/// \endcond

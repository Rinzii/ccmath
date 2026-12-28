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
#include "../../../__internal/predef/attributes/always_inline.hpp"
#include "../../../__internal/support/fp/range_result.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::gen
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	CCM_ALWAYS_INLINE constexpr T cos_gen(T num) noexcept
	{
		if (support::fp::needs_explicit_nan(num))
		{
			return support::fp::nan_from_inputs(num);
		}

		return _internal::impl::sincos_double_detail::sincos_eval<false>(num);
	}

} // namespace ccm::_internal::gen

/// \endcond

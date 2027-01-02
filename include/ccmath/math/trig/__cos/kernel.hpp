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

#include "../../../__internal/config/abi.hpp"
#include "../../../__internal/cpp/type_traits.hpp"
#include "../../../__internal/math/trig/sincos_double_impl.hpp"
#include "../../../__internal/predef/attributes/always_inline.hpp"
#include "../../../__internal/support/fp/range_result.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace gen
	{
		template <typename T, cpp::enable_if_floating_point_t<T> = true>
		CCM_ALWAYS_INLINE constexpr T cos_gen(T num) noexcept
		{
			if (support::fp::needs_explicit_nan(num))
			{
				return support::fp::nan_from_inputs(num);
			}

			return _internal::impl::sincos_double_detail::sincos_eval<false>(num);
		}
	} // namespace gen

CCM_END_INTERNAL_NAMESPACE

/// \endcond

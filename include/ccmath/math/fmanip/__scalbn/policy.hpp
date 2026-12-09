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
#include "ccmath/__internal/support/helpers/internal_ldexp.hpp"
#include "ccmath/math/fmanip/__scalbn/builtin.hpp"
#include "ccmath/math/fmanip/__scalbn/scalbn_double_impl.hpp"
#include "ccmath/math/fmanip/__scalbn/scalbn_float_impl.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	[[nodiscard]] inline T scalbn_rt(T num, int exp) noexcept
	{
		if constexpr (builtin::has_runtime_scalbn<T>)
		{
			return builtin::scalbn_rt(num, exp);
		}
		else if constexpr (std::is_same_v<T, long double>)
		{
			return support::helpers::internal_ldexp(num, exp);
		}
		else
		{
			return detail::dispatch_float_double(
				num,
				[&](float value)
				{
					return scalbn_float(value, exp);
				},
				[&](double value)
				{
					return scalbn_double(value, exp);
				});
		}
	}

} // namespace ccm::_internal::rt

/// \endcond

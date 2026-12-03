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

#include "ccmath/__internal/support/bits.hpp"
#include "ccmath/__internal/support/meta_compare.hpp"

#include <cfloat>
#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::support::helpers
{

#if FLT_EVAL_METHOD == 1
	// check if the type is the same as float
	template <typename T>
	inline constexpr bool check_excess_precision = std::is_same_v<T, float>;
#else
	// check if the type is the same as float or double
	template <typename T>
	inline constexpr bool check_excess_precision = _internal::support::or_v<std::is_same<T, float>, std::is_same<T, double>>;
#endif

	template <typename T>
	constexpr T narrow_eval(T x)
	{
#if FLT_EVAL_METHOD == 0
		return x;
#else // TODO: Not sure if this works correctly on non-FLT_EVAL_METHOD == 0 systems. Needs testing.
		T math_narrow_eval_tmp = x;
		if constexpr (check_excess_precision<T>)
		{
			volatile T volatile_tmp = _internal::support::bit_cast<volatile T>(math_narrow_eval_tmp);
			math_narrow_eval_tmp	= volatile_tmp;
		}

		return math_narrow_eval_tmp;
#endif
	}

} // namespace ccm::_internal::support::helpers

/// \endcond

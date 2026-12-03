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

#include "ccmath/__internal/config/type_support.hpp"
#include "ccmath/__internal/support/always_false.hpp"
#include "ccmath/__internal/support/bits.hpp"
#include "ccmath/__internal/support/fenv/rounding_mode.hpp"
#include "ccmath/__internal/support/fp/fp_bits.hpp"
#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/math/power/__sqrt/builtin.hpp"
#include "ccmath/math/power/__sqrt/kernel.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	T sqrt_rt(T num)
	{
		if constexpr (builtin::has_runtime_sqrt<T>)
		{
			return builtin::sqrt_rt(num);
		}
		else
		{
			return gen::sqrt_gen<T>(num);
		}
	}

} // namespace ccm::_internal::rt

/// \endcond

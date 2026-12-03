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

#include "ccmath/__internal/predef/unlikely.hpp"
#include "ccmath/__internal/support/fenv/rounding_mode.hpp"
#include "ccmath/__internal/support/fp/fp_bits.hpp"
#include "ccmath/math/power/__pow/builtin.hpp"
#include "ccmath/math/power/__pow/kernel.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	T pow_rt(T base, T exp)
	{
#ifndef CCM_CONFIG_TEST_DISABLE_RUNTIME_BUILTIN_POW
		if constexpr (builtin::has_runtime_pow<T>)
		{
			// The runtime builtin lowers to libm, which is not correctly rounded outside round to
			// nearest. Outside FE_TONEAREST use the correctly-rounded generic kernel instead.
			if (CCM_UNLIKELY(support::fenv::get_rounding_mode() != CCM_FE_TONEAREST))
			{
				return gen::pow_gen<T>(base, exp);
			}

			return builtin::pow_rt(base, exp);
		}
#endif
		return gen::pow_gen<T>(base, exp);
	}

} // namespace ccm::_internal::rt

/// \endcond

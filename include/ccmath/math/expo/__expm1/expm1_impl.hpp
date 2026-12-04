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

#include "ccmath/__internal/math/expo/exp_double_impl.hpp"
#include "ccmath/__internal/math/expo/exp_float_impl.hpp"
#include "ccmath/__internal/support/fenv/fenv_support.hpp"
#include "ccmath/__internal/support/fenv/host_fenv.hpp"
#include "ccmath/__internal/support/fenv/rounding_mode.hpp"
#include "ccmath/__internal/support/is_constant_evaluated.hpp"

#include <limits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal
{

	constexpr float expm1_float(float num) noexcept
	{
		return impl::expm1_float_impl(num);
	}

	constexpr double expm1_double(double num) noexcept
	{
		return impl::expm1_double_impl(num);
	}

	[[nodiscard]] constexpr long double expm1_long_double(long double num) noexcept
	{
#ifndef CCM_CONFIG_DETERMINISTIC
		if (num <= -512.0L && num >= -std::numeric_limits<long double>::max())
		{
			if (!support::is_constant_evaluated())
			{
				support::fenv::raise_except_if_required(CCM_FE_INEXACT);
			}

			switch (support::fenv::get_rounding_mode())
			{
			case CCM_FE_UPWARD:
			case CCM_FE_TOWARDZERO: return -1.0L + std::numeric_limits<long double>::epsilon() / 2;
			default				  : return -1.0L;
			}
		}
#endif
		return static_cast<long double>(expm1_double(static_cast<double>(num)));
	}

} // namespace ccm::_internal

/// \endcond

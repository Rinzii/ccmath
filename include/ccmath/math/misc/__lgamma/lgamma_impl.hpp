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

#include "../../../__internal/math/misc/gamma_long_double_impl.hpp"
#include "lgamma_double_impl.hpp"

/// \cond CCMATH_INTERNAL
namespace ccm::_internal
{

	constexpr float lgamma_float(float x) noexcept
	{
		return impl::lgamma_float_impl(x);
	}

	constexpr double lgamma_double(double x) noexcept
	{
		return impl::lgamma_double_impl(x);
	}

	constexpr long double lgamma_wide(long double x) noexcept
	{
		return impl::extended::gamma_impl(x, true);
	}

} // namespace ccm::_internal

/// \endcond

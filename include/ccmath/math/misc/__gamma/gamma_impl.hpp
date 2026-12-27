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

#include "../../../__internal/math/misc/gamma_double_impl.hpp"
#include "../../../__internal/math/misc/gamma_long_double_impl.hpp"
#include "gamma_float_impl.hpp"

/// \cond CCMATH_INTERNAL
namespace ccm::_internal
{

	constexpr float gamma_float(float x) noexcept
	{
		return impl::gamma_float_impl(x);
	}

	constexpr double gamma_double(double x) noexcept
	{
		return impl::gamma_double_impl(x);
	}

	constexpr long double gamma_wide(long double x) noexcept
	{
		return impl::extended::gamma_impl(x, false);
	}

} // namespace ccm::_internal

/// \endcond

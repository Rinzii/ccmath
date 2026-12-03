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

} // namespace ccm::_internal

/// \endcond

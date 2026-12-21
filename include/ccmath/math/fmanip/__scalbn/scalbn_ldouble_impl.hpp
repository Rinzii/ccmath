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

#include "../../../__internal/math/fmanip/ldexp_impl.hpp"

/// \cond CCMATH_INTERNAL
namespace ccm::_internal
{

	constexpr long double scalbn_ldouble(long double num, int exp) noexcept
	{
		return impl::ldexp_impl(num, exp);
	}

	constexpr long double scalbn_ldouble(long double num, long exp) noexcept
	{
		return impl::ldexp_impl(num, exp);
	}

} // namespace ccm::_internal

/// \endcond

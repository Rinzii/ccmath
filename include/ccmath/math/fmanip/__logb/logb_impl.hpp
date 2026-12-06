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

#include "ccmath/__internal/math/fmanip/ilogb_impl.hpp"
#include "ccmath/__internal/predef/unlikely.hpp"
#include "ccmath/__internal/support/fenv/fenv_support.hpp"
#include "ccmath/__internal/support/fenv/host_fenv.hpp"
#include "ccmath/__internal/support/fp/fp_bits.hpp"

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::impl
{

	template <typename T>
	constexpr T logb_impl(T x) noexcept
	{
		using fp_bits_t = support::fp::FPBits<T>;

		fp_bits_t const bits(x);

		if (CCM_UNLIKELY(bits.is_nan()))
		{
			return x;
		}

		if (CCM_UNLIKELY(bits.is_inf()))
		{
			return fp_bits_t::inf().get_val();
		}

		if (CCM_UNLIKELY(bits.is_zero()))
		{
			if (support::is_constant_evaluated())
			{
				support::fenv::set_errno_if_required(ERANGE);
			}

			support::fenv::raise_except_if_required(CCM_FE_DIVBYZERO);
			return -fp_bits_t::inf().get_val();
		}

		return static_cast<T>(ilogb_impl(x));
	}

} // namespace ccm::_internal::impl

/// \endcond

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

#include "ccmath/__internal/support/fenv/fenv_support.hpp"
#include "ccmath/__internal/support/fp/fp_bits.hpp"

#include <cerrno>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::support::fp
{
	// For functions whose exact value is close to x but differs from it for every nonzero subnormal.
	template <typename T>
	[[nodiscard]] constexpr bool constant_inexact_subnormal(T x) noexcept
	{
		const FPBits<T> bits(x);
		if (bits.is_subnormal() && !bits.is_zero())
		{
			fenv::set_errno_if_required(ERANGE);
			return true;
		}

		return false;
	}

	template <typename T>
	[[nodiscard]] constexpr T constant_overflow(types::Sign sign = types::Sign::POS) noexcept
	{
		fenv::set_errno_if_required(ERANGE);
		const int mode = fenv::constant_eval_rounding_mode();
		if (mode == CCM_FE_TOWARDZERO || mode == (sign.is_neg() ? CCM_FE_UPWARD : CCM_FE_DOWNWARD))
		{
			return FPBits<T>::max_normal(sign).get_val();
		}

		return FPBits<T>::inf(sign).get_val();
	}

	// The exact magnitude is at most half the least subnormal.
	template <typename T>
	[[nodiscard]] constexpr T constant_underflow(types::Sign sign = types::Sign::POS) noexcept
	{
		fenv::set_errno_if_required(ERANGE);
		const int mode = fenv::constant_eval_rounding_mode();
		return mode == (sign.is_neg() ? CCM_FE_DOWNWARD : CCM_FE_UPWARD) ? FPBits<T>::min_subnormal(sign).get_val() : FPBits<T>::zero(sign).get_val();
	}
} // namespace ccm::_internal::support::fp

/// \endcond

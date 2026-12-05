/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

// Portions of this code were borrowed from the LLVM Project,
// under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#pragma once

#include "ccmath/__internal/math/misc/gamma_double_impl.hpp"
#include "ccmath/__internal/predef/unlikely.hpp"
#include "ccmath/__internal/support/fenv/fenv_support.hpp"
#include "ccmath/__internal/support/fenv/host_fenv.hpp"
#include "ccmath/__internal/support/fp/fp_bits.hpp"
#include "ccmath/__internal/support/fp/range_result.hpp"
#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/math/nearest/__floor/kernel.hpp"
#include "ccmath/math/nearest/__floor/policy.hpp"

#include <cerrno>
#include <cstdint>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::impl
{

	constexpr float gamma_float_impl(float x) noexcept
	{
		using fp_bits = support::fp::FPBits<float>;
		fp_bits xbits(x);

		if (CCM_UNLIKELY(xbits.is_nan() || xbits.is_inf()))
		{
			if (xbits.is_inf() && xbits.is_neg())
			{
				support::fenv::raise_except_if_required(CCM_FE_INVALID);
				support::fenv::set_errno_if_required(EDOM);
				return fp_bits::quiet_nan().get_val();
			}

			if (xbits.is_signaling_nan())
			{
				support::fenv::raise_except_if_required(CCM_FE_INVALID);
				return fp_bits::quiet_nan().get_val();
			}

			return x;
		}

		if (CCM_UNLIKELY(xbits.is_zero()))
		{
			support::fenv::raise_except_if_required(CCM_FE_DIVBYZERO);
			support::fenv::set_errno_if_required(ERANGE);
			return fp_bits::inf(xbits.sign()).get_val();
		}

		if (support::is_constant_evaluated())
		{
			if (xbits.abs().get_val() <= 0x1p-128F || x >= 0x1.18522p5F)
			{
				return support::fp::constant_overflow<float>(xbits.sign());
			}

			const double wide	   = gamma_double_impl(static_cast<double>(x));
			const double magnitude = support::fp::FPBits<double>(wide).abs().get_val();
			if (magnitude <= 0x1p-150)
			{
				return support::fp::constant_underflow<float>(support::fp::FPBits<double>(wide).sign());
			}

			const auto result = static_cast<float>(wide);
			if (fp_bits(result).is_subnormal())
			{
				support::fenv::set_errno_if_required(ERANGE);
			}

			return result;
		}

		if (CCM_UNLIKELY(!xbits.is_neg() && x >= 34.8F))
		{
			support::fenv::raise_except_if_required(CCM_FE_OVERFLOW | CCM_FE_INEXACT);
			support::fenv::set_errno_if_required(ERANGE);
			return fp_bits::inf().get_val();
		}

		const double result = gamma_double_impl(static_cast<double>(x));

		if (CCM_UNLIKELY(!xbits.is_neg() && support::fp::FPBits<double>(result).is_inf()))
		{
			return fp_bits::max_normal().get_val();
		}

		if (CCM_UNLIKELY(xbits.is_neg() && result != 0.0 && fp_bits(static_cast<float>(result)).is_zero()))
		{
			support::fenv::set_errno_if_required(ERANGE);
			const double xd = static_cast<double>(x);
			const bool odd	= static_cast<std::int32_t>(support::is_constant_evaluated() ? gen::floor_gen(xd) : rt::floor_rt(xd)) & 1;
			return odd ? -0.0F : 0.0F;
		}

		return static_cast<float>(result);
	}

} // namespace ccm::_internal::impl

/// \endcond

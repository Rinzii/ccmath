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

#include "../../../__internal/config/abi.hpp"
#include "../../../__internal/math/misc/gamma_data.hpp"
#include "../../../__internal/math/misc/gamma_double_impl.hpp"
#include "../../../__internal/predef/unlikely.hpp"
#include "../../../__internal/support/fenv/fenv_support.hpp"
#include "../../../__internal/support/fenv/host_fenv.hpp"
#include "../../../__internal/support/fp/fp_bits.hpp"
#include "../../../__internal/support/fp/range_result.hpp"
#include "../../../__internal/support/is_constant_evaluated.hpp"

#include <cerrno>

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace impl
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

			if (CCM_UNLIKELY(x >= 0x1.18522p5F || xbits.abs().uintval() <= fp_bits(0x1p-128F).uintval()))
			{
				return support::fp::overflow_result<float>(xbits.sign());
			}

			const double wide =
				support::is_constant_evaluated() ? gamma_double_impl(static_cast<double>(x)) : gamma_double_impl<data::k_gamma_coeffs>(static_cast<double>(x));
			using WideBits = support::fp::FPBits<double>;
			const WideBits result(wide);

			// An ordered comparison with a domain NaN can raise invalid.
			if (CCM_UNLIKELY(result.abs().uintval() <= WideBits(0x1p-150).uintval()))
			{
				return support::fp::underflow_result<float>(result.sign());
			}

			const auto narrowed = static_cast<float>(wide);
			if (CCM_UNLIKELY(fp_bits(narrowed).is_subnormal()))
			{
				support::fenv::set_errno_if_required(ERANGE);
			}

			return narrowed;
		}
	} // namespace impl

CCM_END_INTERNAL_NAMESPACE

/// \endcond

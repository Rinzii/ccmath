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

#include "../../../__internal/config/abi.hpp"
#include "../../../__internal/math/fmanip/ilogb_impl.hpp"
#include "../../../__internal/predef/unlikely.hpp"
#include "../../../__internal/support/fenv/fenv_support.hpp"
#include "../../../__internal/support/fenv/host_fenv.hpp"
#include "../../../__internal/support/fp/fp_bits.hpp"
#include "../../../__internal/support/fp/range_result.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace impl
	{
		template <typename T>
		constexpr T logb_impl(T x) noexcept
		{
			using fp_bits_t = support::fp::FPBits<T>;

			fp_bits_t const bits(x);

			if (bits.is_normal())
			{
				return static_cast<T>(bits.get_exponent());
			}

			if (CCM_UNLIKELY(bits.is_nan()))
			{
				return support::fp::nan_from_inputs(x);
			}

			if (CCM_UNLIKELY(bits.is_inf()))
			{
				return fp_bits_t::inf().get_val();
			}

			if (CCM_UNLIKELY(bits.is_zero()))
			{
				support::fenv::report_error(ERANGE, CCM_FE_DIVBYZERO);
				return -fp_bits_t::inf().get_val();
			}

			return static_cast<T>(ilogb_impl(x));
		}
	} // namespace impl

CCM_END_INTERNAL_NAMESPACE

/// \endcond

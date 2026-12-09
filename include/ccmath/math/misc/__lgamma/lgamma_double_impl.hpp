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

#include "ccmath/__internal/math/misc/gamma_data.hpp"
#include "ccmath/__internal/math/misc/gamma_double_impl.hpp"
#include "ccmath/__internal/predef/unlikely.hpp"
#include "ccmath/__internal/support/fenv/fenv_support.hpp"
#include "ccmath/__internal/support/fenv/host_fenv.hpp"
#include "ccmath/__internal/support/fp/fp_bits.hpp"
#include "ccmath/__internal/support/fp/range_result.hpp"
#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/math/basic/__fabs/kernel.hpp"
#include "ccmath/math/basic/__fabs/policy.hpp"
#include "ccmath/math/expo/__log/kernel.hpp"
#include "ccmath/math/expo/__log1p/kernel.hpp"
#include "ccmath/math/nearest/__floor/kernel.hpp"
#include "ccmath/math/nearest/__floor/policy.hpp"
#include "ccmath/math/numbers.hpp"
#include "ccmath/math/trig/__sin/kernel.hpp"

#include <cerrno>
#include <cstdint>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::impl
{

	namespace lgamma_detail
	{
		using fp_bits = support::fp::FPBits<double>;

		constexpr double log_abs(double x) noexcept
		{
			return gen::log_gen(support::is_constant_evaluated() ? gen::abs(x) : rt::fabs_rt(x));
		}

		constexpr double stirling(double x) noexcept
		{
			const double inv_x	= 1.0 / x;
			const double inv_x2 = inv_x * inv_x;
			const double tail	= 1.0 / 1188.0 + inv_x2 * (-691.0 / 360360.0 + inv_x2 / 156.0);
			const double corr	= inv_x * (1.0 / 12.0 + inv_x2 * (-1.0 / 360.0 + inv_x2 * (1.0 / 1260.0 + inv_x2 * (-1.0 / 1680.0 + inv_x2 * tail))));

			const double log_x	  = gen::log_gen(x);
			const double tail_log = 0.5 * (gen::log_gen(2.0 * numbers::pi_v<double>) - log_x) + corr;
			return types::exact_fma(x, log_x - 1.0, tail_log);
		}

		constexpr double log_gamma_reduce(double x) noexcept
		{
			const auto reduced	   = detail::gamma_reduce(x);
			const auto product	   = reduced.product.hi < 0.0 ? types::DoubleDouble{-reduced.product.hi, -reduced.product.lo} : reduced.product;
			const double numerator = detail::gamma_polynomial<data::k_gamma_double_coeffs>(reduced.offset);
			if (!reduced.divide)
			{
				return gen::log_gen(numerator * product.hi);
			}

			if (numerator < 0.5 * product.hi || numerator > 1.5 * product.hi)
			{
				return gen::log_gen(numerator / product.hi);
			}

			types::DoubleDouble f{data::k_gamma_double_coeffs.back(), data::k_gamma_double_coeffs_lo.back()};
			for (auto i = data::k_gamma_double_coeffs.size() - 1; i > 0; --i)
			{
				const auto term = detail::gamma_product(f, {reduced.offset, 0.0});
				const auto sum	= types::two_sum(data::k_gamma_double_coeffs[i - 1], term.hi);
				f				= types::exact_add(sum.hi, sum.lo + (data::k_gamma_double_coeffs_lo[i - 1] + term.lo));
			}

			const double difference = (f.hi - product.hi) + (f.lo - product.lo);
			return gen::log1p_gen(difference / product.hi);
		}

	} // namespace lgamma_detail

	constexpr double lgamma_double_impl(double x) noexcept
	{
		using lgamma_detail::fp_bits;
		fp_bits xbits(x);

		if (CCM_UNLIKELY(xbits.is_nan()))
		{
			if (xbits.is_signaling_nan())
			{
				support::fenv::raise_except_if_required(CCM_FE_INVALID);
				return fp_bits::quiet_nan().get_val();
			}

			return x;
		}

		if (CCM_UNLIKELY(xbits.is_inf()))
		{
			if (xbits.is_neg() && !support::is_constant_evaluated())
			{
				support::fenv::raise_except_if_required(CCM_FE_INVALID);
				support::fenv::set_errno_if_required(EDOM);
			}

			return fp_bits::inf().get_val();
		}

		if (CCM_UNLIKELY(xbits.is_zero()))
		{
			support::fenv::raise_except_if_required(CCM_FE_DIVBYZERO);
			support::fenv::set_errno_if_required(ERANGE);
			return fp_bits::inf().get_val();
		}

		if (x >= 0x1p1000)
		{
			// The first binary64 argument whose log-gamma exceeds the finite range.
			if (x >= 0x1.754d9278b51a8p1014)
			{
				return support::fp::overflow_result<double>();
			}

			// Subtract before scaling so x * log(x) does not overflow prematurely.
			return x * (gen::log_gen(x) - 1.0);
		}

		if (CCM_UNLIKELY(detail::is_integer(x)))
		{
			if (x <= 0.0)
			{
				support::fenv::raise_except_if_required(CCM_FE_INVALID);
				support::fenv::set_errno_if_required(EDOM);
				return fp_bits::inf().get_val();
			}

			if (x <= 2.0)
			{
				return 0.0;
			}
		}

		if (CCM_UNLIKELY((support::is_constant_evaluated() ? gen::abs(x) : rt::fabs_rt(x)) <= 0x1p-53))
		{
			return -lgamma_detail::log_abs(x);
		}

		if (CCM_UNLIKELY(x >= 8.0))
		{
			return lgamma_detail::stirling(x);
		}

		if (CCM_UNLIKELY(x < -32.0))
		{
			const double fraction = x - support::fp::nearest_integer(x);
			return gen::log_gen(numbers::pi_v<double>) - lgamma_detail::log_abs(x) - lgamma_detail::log_abs(gen::sin_gen(numbers::pi_v<double> * fraction)) -
				   lgamma_double_impl(-x);
		}

		return lgamma_detail::log_gamma_reduce(x);
	}

	constexpr float lgamma_float_impl(float x) noexcept
	{
		if (support::is_constant_evaluated() && x >= 0x1.895f1cp121F && support::fp::FPBits<float>(x).is_finite())
		{
			return support::fp::constant_overflow<float>();
		}

		return static_cast<float>(lgamma_double_impl(static_cast<double>(x)));
	}

} // namespace ccm::_internal::impl

/// \endcond

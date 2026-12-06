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
			const double corr	= inv_x * (0x1.5555555555555p-3 + inv_x2 * (-0x1.6c16c16c16c17p-7 + inv_x2 * 0x1.00a01a01a01a1p-7));
			return (x - 0.5) * gen::log_gen(x) - x + 0.5 * gen::log_gen(2.0 * numbers::pi_v<double>) + corr;
		}

		constexpr double log_gamma_reduce(double xd) noexcept
		{
			double w{};
			const double f = detail::gamma_reduce(xd, w);
			return gen::log_gen(f) + log_abs(w);
		}

		constexpr double positive_lfactorial(std::int32_t k) noexcept
		{
			if (k <= 2)
			{
				return 0.0;
			}

			double sum = 0.0;
			for (std::int32_t i = 2; i < k; ++i)
			{
				sum += gen::log_gen(static_cast<double>(i));
			}

			return sum;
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

		if (support::is_constant_evaluated() && x >= 0x1p1000)
		{
			// The first binary64 argument whose log-gamma exceeds the finite range.
			if (x >= 0x1.754d9278b51a8p1014)
			{
				return support::fp::constant_overflow<double>();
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

			if (support::is_constant_evaluated())
			{
				if (x <= 170.0)
				{
					return lgamma_detail::positive_lfactorial(static_cast<std::int32_t>(x));
				}

				return lgamma_detail::stirling(x);
			}

			const auto k = static_cast<std::int32_t>(rt::floor_rt(x));
			if (k <= 170)
			{
				return lgamma_detail::positive_lfactorial(k);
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

		if (CCM_UNLIKELY(x < 0.0))
		{
			return gen::log_gen(numbers::pi_v<double>) - lgamma_detail::log_abs(x) - lgamma_detail::log_abs(gen::sin_gen(numbers::pi_v<double> * x)) -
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

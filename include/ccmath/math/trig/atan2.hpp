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

#include "ccmath/__internal/math/trig/inv_trig_impl.hpp"
#include "ccmath/__internal/support/fenv/fenv_support.hpp"
#include "ccmath/__internal/support/fenv/rounding_mode.hpp"
#include "ccmath/__internal/support/fp/fp_bits.hpp"
#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/math/trig/__atan2/builtin.hpp"
#include "ccmath/math/trig/__atan2/policy.hpp"

#include <cerrno>
#include <type_traits>

namespace ccm
{

	/**
	 * \brief Computes the principal value of the arc tangent of y/x, using signs to determine quadrant.
	 * \tparam T Floating-point type.
	 * \param y Numerator component.
	 * \param x Denominator component.
	 * \return Angle in radians in the correct quadrant.
	 */
	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
	constexpr T atan2(T y, T x)
	{
		if (!_internal::support::is_constant_evaluated())
		{
			return _internal::rt::atan2_rt(y, x);
		}

		const T reference = _internal::impl::atan2_impl(y, x);

		// A zero from a finite nonzero ratio is underflow, unlike atan2(0, x) or atan2(y, +inf).
		if (x > T(0) && y != T(0) && _internal::support::fp::FPBits<T>(x).is_finite() && _internal::support::fp::FPBits<T>(reference).is_subnormal())
		{
			_internal::support::fenv::set_errno_if_required(ERANGE);
		}

		if constexpr (_internal::builtin::has_constexpr_atan2<T>)
		{
			if (_internal::support::fenv::constant_eval_rounding_mode() == CCM_FE_TONEAREST && _internal::builtin::can_fold(reference, y, x))
			{
				return _internal::builtin::atan2_ct(y, x);
			}
		}

		return reference;
	}

	/**
	 * \brief Computes two-argument arc tangent for float inputs.
	 * \param y Numerator component.
	 * \param x Denominator component.
	 * \return Angle in radians as float.
	 */
	constexpr float atan2f(float y, float x)
	{
		return ccm::atan2<float>(y, x);
	}

	/**
	 * \brief Computes two-argument arc tangent for long double inputs.
	 * \param y Numerator component.
	 * \param x Denominator component.
	 * \return Angle in radians as long double.
	 */
	constexpr long double atan2l(long double y, long double x)
	{
		return ccm::atan2<long double>(y, x);
	}

} // namespace ccm

/// \ingroup trig

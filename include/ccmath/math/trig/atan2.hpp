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
#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/math/trig/__atan2/builtin.hpp"
#include "ccmath/math/trig/__atan2/policy.hpp"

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

		T reference{};
		if constexpr (std::is_same_v<T, float>)
		{
			reference = _internal::impl::atan2_float(y, x);
		}
		else if constexpr (std::is_same_v<T, double>)
		{
			reference = _internal::impl::atan2_double(y, x);
		}
		else
		{
			reference = static_cast<long double>(_internal::impl::atan2_double(static_cast<double>(y), static_cast<double>(x)));
		}

		if constexpr (_internal::builtin::has_constexpr_atan2<T>)
		{
			if (_internal::builtin::can_fold(reference, y, x))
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

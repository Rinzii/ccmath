/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

/**
 * \file ccmath/math/trig/atan2.hpp
 * \ingroup trig
 * \brief Angles from Cartesian coordinates.
 */

#pragma once

#include "ccmath/__internal/math/trig/inv_trig_impl.hpp"
#include "ccmath/__internal/support/cmath_result.hpp"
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
	 * \addtogroup trig
	 * \{
	 */

	/**
	 * \brief Computes the angle from the positive x-axis to the point (x, y).
	 * \tparam T Floating-point type of the arguments and result.
	 * \param y Vertical coordinate.
	 * \param x Horizontal coordinate.
	 * \return An angle in [-π, π] radians, with the quadrant determined by both signs.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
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
	 * \brief Computes the angle after converting both coordinates to a common floating-point type.
	 * \tparam Arithmetic1 Arithmetic type of the vertical coordinate.
	 * \tparam Arithmetic2 Arithmetic type of the horizontal coordinate.
	 * \param y Vertical coordinate.
	 * \param x Horizontal coordinate.
	 * \return The angle in radians in the common floating-point type.
	 */
	template <typename Arithmetic1, typename Arithmetic2, _internal::support::enable_if_arithmetic_t<Arithmetic1, Arithmetic2> = true>
	constexpr auto atan2(Arithmetic1 y, Arithmetic2 x) -> _internal::support::cmath_result_t<Arithmetic1, Arithmetic2>
	{
		using result_type = _internal::support::cmath_result_t<Arithmetic1, Arithmetic2>;
		return ccm::atan2<result_type>(static_cast<result_type>(y), static_cast<result_type>(x));
	}

	/**
	 * \brief Single-precision form of ccm::atan2.
	 * \param y Vertical coordinate.
	 * \param x Horizontal coordinate.
	 * \return The angle in radians as a float.
	 */
	constexpr float atan2f(float y, float x)
	{
		return ccm::atan2<float>(y, x);
	}

	/**
	 * \brief Long double form of ccm::atan2.
	 * \param y Vertical coordinate.
	 * \param x Horizontal coordinate.
	 * \return The angle in radians as a long double.
	 */
	constexpr long double atan2l(long double y, long double x)
	{
		return ccm::atan2<long double>(y, x);
	}

	/**
	 * \}
	 */

} // namespace ccm

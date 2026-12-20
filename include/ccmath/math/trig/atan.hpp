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
 * \file ccmath/math/trig/atan.hpp
 * \ingroup trig
 * \brief Inverse tangent in radians.
 */

#pragma once

#include "../../__internal/math/trig/inv_trig_impl.hpp"
#include "../../__internal/support/fenv/rounding_mode.hpp"
#include "../../__internal/support/fp/range_result.hpp"
#include "../../__internal/support/is_constant_evaluated.hpp"
#include "__atan/builtin.hpp"
#include "__atan/policy.hpp"

#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup trig
	 * \{
	 */

	/**
	 * \brief Computes the principal inverse tangent.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Tangent of the angle.
	 * \return An angle in [-π/2, π/2] radians.
	 */
	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
	constexpr T atan(T num)
	{
		if (_internal::support::fp::is_deterministic_nan(num))
		{
			return _internal::support::fp::nan_from_inputs(num);
		}

		if (!_internal::support::is_constant_evaluated())
		{
			return _internal::rt::atan_rt(num);
		}

		const T reference = _internal::impl::atan_impl<T, double>(num);
		if constexpr (_internal::builtin::has_constexpr_atan<T>)
		{
			if (_internal::support::fenv::constant_eval_rounding_mode() == CCM_FE_TONEAREST && _internal::builtin::can_fold(reference, num))
			{
				return _internal::builtin::atan_ct(num);
			}
		}

		return reference;
	}

	/**
	 * \brief Computes the inverse tangent after converting the argument to double.
	 * \tparam Integer Integral type of the argument.
	 * \param num Tangent of the angle.
	 * \return The principal angle in radians as a double.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double atan(Integer num)
	{
		return ccm::atan<double>(static_cast<double>(num));
	}

	/**
	 * \brief Single-precision form of ccm::atan.
	 * \param num Tangent of the angle.
	 * \return The principal angle in radians as a float.
	 */
	constexpr float atanf(float num)
	{
		return ccm::atan<float>(num);
	}

	/**
	 * \brief Long double form of ccm::atan.
	 * \param num Tangent of the angle.
	 * \return The principal angle in radians as a long double.
	 */
	constexpr long double atanl(long double num)
	{
		return ccm::atan<long double>(num);
	}

	/**
	 * \}
	 */

} // namespace ccm

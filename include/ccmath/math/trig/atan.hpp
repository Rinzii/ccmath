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
#include "ccmath/__internal/support/fp/range_result.hpp"
#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/math/trig/__atan/builtin.hpp"
#include "ccmath/math/trig/__atan/policy.hpp"

#include <type_traits>

namespace ccm
{

	/**
	 * \brief Computes the principal value of the inverse tangent in radians.
	 * \tparam T Floating-point type.
	 * \param num Floating-point value.
	 * \return Inverse tangent of num in radians.
	 */
	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
	constexpr T atan(T num)
	{
		if (!_internal::support::is_constant_evaluated())
		{
			return _internal::rt::atan_rt(num);
		}

		if (_internal::support::fp::constant_inexact_subnormal(num))
		{
			return num;
		}

		T reference{};
		if constexpr (std::is_same_v<T, float>)
		{
			reference = _internal::impl::atan_float(num);
		}
		else if constexpr (std::is_same_v<T, double>)
		{
			reference = _internal::impl::atan_double(num);
		}
		else
		{
			reference = static_cast<long double>(_internal::impl::atan_double(static_cast<double>(num)));
		}

		if constexpr (_internal::builtin::has_constexpr_atan<T>)
		{
			if (_internal::builtin::can_fold(reference, num))
			{
				return _internal::builtin::atan_ct(num);
			}
		}

		return reference;
	}

	/**
	 * \brief Computes inverse tangent of an integer input after promotion to double.
	 * \tparam Integer Integral type.
	 * \param num Input value.
	 * \return Inverse tangent in radians as double.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double atan(Integer num)
	{
		return ccm::atan<double>(static_cast<double>(num));
	}

	/**
	 * \brief Computes inverse tangent for float.
	 * \param num Input value.
	 * \return Inverse tangent in radians as float.
	 */
	constexpr float atanf(float num)
	{
		return ccm::atan<float>(num);
	}

	/**
	 * \brief Computes inverse tangent for long double.
	 * \param num Input value.
	 * \return Inverse tangent in radians as long double.
	 */
	constexpr long double atanl(long double num)
	{
		return ccm::atan<long double>(num);
	}

} // namespace ccm

/// \ingroup trig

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
#include "ccmath/math/trig/__acos/builtin.hpp"
#include "ccmath/math/trig/__acos/policy.hpp"

#include <cerrno>
#include <limits>
#include <type_traits>

namespace ccm
{

	/**
	 * \brief Computes the principal value of the inverse cosine in radians.
	 * \tparam T Floating-point type.
	 * \param num Floating-point value, typically in [-1, 1].
	 * \return Inverse cosine of num in radians.
	 */
	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
	constexpr T acos(T num)
	{
		if (!_internal::support::is_constant_evaluated())
		{
			return _internal::rt::acos_rt(num);
		}

		T reference{};
		if constexpr (std::is_same_v<T, float>)
		{
			reference = _internal::impl::acos_float(num);
		}
		else if constexpr (std::is_same_v<T, double>)
		{
			reference = _internal::impl::acos_double(num);
		}
		else
		{
			// Check the original argument before narrowing can round it to an endpoint.
			if (num < T(-1) || num > T(1))
			{
				_internal::support::fenv::set_errno_if_required(EDOM);
				return std::numeric_limits<T>::quiet_NaN();
			}

			reference = static_cast<long double>(_internal::impl::acos_double(static_cast<double>(num)));
		}

		if constexpr (_internal::builtin::has_constexpr_acos<T>)
		{
			if (_internal::builtin::can_fold(reference, num))
			{
				return _internal::builtin::acos_ct(num);
			}
		}

		return reference;
	}

	/**
	 * \brief Computes inverse cosine of an integer input after promotion to double.
	 * \tparam Integer Integral type.
	 * \param num Input value.
	 * \return Inverse cosine in radians as double.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double acos(Integer num)
	{
		return ccm::acos<double>(static_cast<double>(num));
	}

	/**
	 * \brief Computes inverse cosine for float.
	 * \param num Input value.
	 * \return Inverse cosine in radians as float.
	 */
	constexpr float acosf(float num)
	{
		return ccm::acos<float>(num);
	}

	/**
	 * \brief Computes inverse cosine for long double.
	 * \param num Input value.
	 * \return Inverse cosine in radians as long double.
	 */
	constexpr long double acosl(long double num)
	{
		return ccm::acos<long double>(num);
	}

} // namespace ccm

/// \ingroup trig

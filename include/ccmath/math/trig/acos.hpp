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
 * \file ccmath/math/trig/acos.hpp
 * \ingroup trig
 * \brief Inverse cosine in radians.
 */

#pragma once

#include "ccmath/__internal/math/trig/inv_trig_impl.hpp"
#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/math/trig/__acos/builtin.hpp"
#include "ccmath/math/trig/__acos/policy.hpp"

#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup trig
	 * \{
	 */

	/**
	 * \brief Computes the principal inverse cosine.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Cosine in the interval [-1, 1].
	 * \return An angle in [0, π] radians, or NaN for a value outside the domain.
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
			reference = _internal::impl::asin_acos_long_double<_internal::impl::acos_double>(num);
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
	 * \brief Computes the inverse cosine after converting the argument to double.
	 * \tparam Integer Integral type of the argument.
	 * \param num Integer in the interval [-1, 1].
	 * \return The principal angle in radians as a double.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double acos(Integer num)
	{
		return ccm::acos<double>(static_cast<double>(num));
	}

	/**
	 * \brief Single-precision form of ccm::acos.
	 * \param num Cosine in the interval [-1, 1].
	 * \return The principal angle in radians as a float.
	 */
	constexpr float acosf(float num)
	{
		return ccm::acos<float>(num);
	}

	/**
	 * \brief Long double form of ccm::acos.
	 * \param num Cosine in the interval [-1, 1].
	 * \return The principal angle in radians as a long double.
	 */
	constexpr long double acosl(long double num)
	{
		return ccm::acos<long double>(num);
	}

	/**
	 * \}
	 */

} // namespace ccm

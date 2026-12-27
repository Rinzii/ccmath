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
 * \file ccmath/math/misc/lgamma.hpp
 * \ingroup misc
 * \brief Logarithms of absolute values of the gamma function.
 */

#pragma once

#include "../../__internal/support/fp/range_result.hpp"
#include "../../__internal/support/is_constant_evaluated.hpp"
#include "__lgamma/lgamma_impl.hpp"
#include "__lgamma/policy.hpp"

#include <limits>
#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup misc
	 * \{
	 */

	/**
	 * \brief Computes the natural logarithm of the absolute value of the gamma function.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Argument of the gamma function.
	 * \return The natural logarithm of the absolute value of ccm::tgamma(num). Nonpositive integers give positive infinity.
	 */
	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
	constexpr T lgamma(T num)
	{
		if (_internal::support::fp::is_deterministic_nan(num))
		{
			return _internal::support::fp::nan_from_inputs(num);
		}

		if (!_internal::support::is_constant_evaluated())
		{
			return _internal::rt::lgamma_rt(num);
		}

		if constexpr (std::is_same_v<T, float>)
		{
			return _internal::lgamma_float(num);
		}
		else if constexpr (std::numeric_limits<T>::digits > std::numeric_limits<double>::digits)
		{
			return _internal::lgamma_wide(num);
		}
		else
		{
			return static_cast<T>(_internal::lgamma_double(static_cast<double>(num)));
		}
	}

	/**
	 * \brief Computes the log of the absolute value of gamma after converting an integer to double.
	 * \tparam Integer Integer type of the argument.
	 * \param num Integer argument of the gamma function.
	 * \return The natural logarithm of the absolute value of ccm::tgamma(num) as a double.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double lgamma(Integer num)
	{
		return ccm::lgamma<double>(static_cast<double>(num));
	}

	/**
	 * \brief Single-precision form of ccm::lgamma.
	 * \param num Argument of the gamma function.
	 * \return The natural logarithm of the absolute value of ccm::tgamma(num) as a float.
	 */
	constexpr float lgammaf(float num)
	{
		return ccm::lgamma<float>(num);
	}

	/**
	 * \brief Long double form of ccm::lgamma.
	 * \param num Argument of the gamma function.
	 * \return The natural logarithm of the absolute value of ccm::tgamma(num) as a long double.
	 */
	constexpr long double lgammal(long double num)
	{
		return ccm::lgamma<long double>(num);
	}

	/**
	 * \}
	 */

} // namespace ccm

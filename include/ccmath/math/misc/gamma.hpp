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
 * \file ccmath/math/misc/gamma.hpp
 * \ingroup misc
 * \brief The gamma function and its ccm::gamma aliases.
 */

#pragma once

#include "../../__internal/support/fp/range_result.hpp"
#include "../../__internal/support/is_constant_evaluated.hpp"
#include "__gamma/builtin.hpp"
#include "__gamma/gamma_impl.hpp"
#include "__gamma/policy.hpp"

#include <limits>
#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup misc
	 * \{
	 */

	/**
	 * \brief Evaluates the gamma function.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Argument of the gamma function.
	 * \return The value of the gamma function at num. Negative integers give NaN.
	 */
	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
	constexpr T tgamma(T num)
	{
		if (_internal::support::fp::is_deterministic_nan(num))
		{
			return _internal::support::fp::nan_from_inputs(num);
		}

		if (!_internal::support::is_constant_evaluated())
		{
			return _internal::rt::gamma_rt(num);
		}

		T reference{};
		if constexpr (std::is_same_v<T, float>)
		{
			reference = _internal::gamma_float(num);
		}
		else if constexpr (std::is_same_v<T, double>)
		{
			reference = _internal::gamma_double(num);
		}
		else if constexpr (std::numeric_limits<T>::max_exponent > std::numeric_limits<double>::max_exponent)
		{
			reference = _internal::gamma_wide(num);
		}
		else
		{
			reference = static_cast<T>(_internal::gamma_double(static_cast<double>(num)));
		}

		if constexpr (_internal::builtin::has_constexpr_gamma<T>)
		{
			if (_internal::builtin::can_fold(reference, num))
			{
				return _internal::builtin::gamma_ct(num);
			}
		}

		return reference;
	}

	/**
	 * \brief Evaluates the gamma function after converting an integer to double.
	 * \tparam Integer Integer type of the argument.
	 * \param num Integer argument of the gamma function.
	 * \return The value of the gamma function at num as a double.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double tgamma(Integer num)
	{
		return ccm::tgamma<double>(static_cast<double>(num));
	}

	/**
	 * \brief Alias for the floating-point overload of ccm::tgamma.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Argument of the gamma function.
	 * \return The value of the gamma function at num.
	 */
	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
	constexpr T gamma(T num)
	{
		return ccm::tgamma(num);
	}

	/**
	 * \brief Alias for the integer overload of ccm::tgamma.
	 * \tparam Integer Integer type of the argument.
	 * \param num Integer argument of the gamma function.
	 * \return The value of the gamma function at num as a double.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double gamma(Integer num)
	{
		return ccm::tgamma(num);
	}

	/**
	 * \brief Single-precision form of ccm::tgamma.
	 * \param num Argument of the gamma function.
	 * \return The value of the gamma function at num as a float.
	 */
	constexpr float tgammaf(float num)
	{
		return ccm::tgamma<float>(num);
	}

	/**
	 * \brief Long double form of ccm::tgamma.
	 * \param num Argument of the gamma function.
	 * \return The value of the gamma function at num as a long double.
	 */
	constexpr long double tgammal(long double num)
	{
		return ccm::tgamma<long double>(num);
	}

	/**
	 * \}
	 */

} // namespace ccm

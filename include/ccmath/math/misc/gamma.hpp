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

#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/math/misc/__gamma/builtin.hpp"
#include "ccmath/math/misc/__gamma/gamma_impl.hpp"
#include "ccmath/math/misc/__gamma/policy.hpp"

#include <limits>
#include <type_traits>

namespace ccm
{

	/**
	 * \brief Computes the gamma function using the standard std::tgamma entry point.
	 * \tparam T floating-point or integer type
	 * \param num floating-point or integer value
	 * \return If no errors occur, the gamma function value of num is returned.
	 */
	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
	constexpr T tgamma(T num)
	{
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
	 * \brief Computes the gamma function after promoting an integer input to double.
	 * \tparam Integer Integral type.
	 * \param num Integer value.
	 * \return Gamma function value of num as double.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double tgamma(Integer num)
	{
		return ccm::tgamma<double>(static_cast<double>(num));
	}

	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
	constexpr T gamma(T num)
	{
		return ccm::tgamma(num);
	}

	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double gamma(Integer num)
	{
		return ccm::tgamma(num);
	}

	/**
	 * \brief Computes the gamma function for float.
	 * \param num Floating-point value.
	 * \return Gamma function value of num as float.
	 */
	constexpr float tgammaf(float num)
	{
		return ccm::tgamma<float>(num);
	}

	/**
	 * \brief Computes the gamma function for long double.
	 * \param num Floating-point value.
	 * \return Gamma function value of num as long double.
	 */
	constexpr long double tgammal(long double num)
	{
		return ccm::tgamma<long double>(num);
	}

} // namespace ccm

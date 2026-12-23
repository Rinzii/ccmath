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

#include "../../__internal/math/misc/gamma_central.hpp"
#include "../../__internal/math/misc/gamma_double_impl.hpp"
#include "../../__internal/math/misc/gamma_extended.hpp"
#include "../../__internal/support/fp/range_result.hpp"
#include "__gamma/gamma_float_impl.hpp"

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
		if (_internal::support::fp::needs_explicit_nan(num))
		{
			return _internal::support::fp::nan_from_inputs(num);
		}

		if constexpr (std::numeric_limits<T>::digits <= 53)
		{
			// Check the original encoding before widening a signaling float NaN.
			using Bits		  = _internal::support::fp::FPBits<T>;
			constexpr auto lo = Bits(T(0.5)).uintval();
			constexpr auto hi = Bits(T(8)).uintval();
			if (Bits(num).uintval() - lo < hi - lo)
			{
				const double x = static_cast<double>(num);
				const auto raw = _internal::support::fp::FPBits<double>(x).uintval();
				return _internal::impl::gamma_central<false, T>(x, raw);
			}
		}

		if constexpr (std::is_same_v<T, float>)
		{
			return _internal::impl::gamma_float_impl(num);
		}
#if defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT80) || defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT128)
		else if constexpr (std::is_same_v<T, long double>)
		{
			return _internal::impl::ExtendedGamma<T>::template evaluate<false>(num);
		}
#endif
		else
		{
			return static_cast<T>(_internal::impl::gamma_double_impl(static_cast<double>(num)));
		}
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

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

#include "../../__internal/config/abi.hpp"
#include "../../__internal/cpp/limits.hpp"
#include "../../__internal/cpp/type_traits.hpp"
#include "../../__internal/math/misc/gamma_central.hpp"
#include "../../__internal/math/misc/gamma_extended.hpp"
#include "../../__internal/support/fp/range_result.hpp"
#include "__lgamma/lgamma_double_impl.hpp"

CCM_BEGIN_NAMESPACE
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
	template <typename T, _internal::cpp::enable_if_non_integral_t<T> = true>
	constexpr T lgamma(T num)
	{
		if (_internal::support::fp::needs_explicit_nan(num))
		{
			return _internal::support::fp::nan_from_inputs(num);
		}

		using value_type = _internal::cpp::remove_cv_t<T>;
		if constexpr (_internal::cpp::numeric_limits<value_type>::digits <= 53)
		{
			// Check the original encoding before widening a signaling float NaN.
			using Bits		  = _internal::support::fp::FPBits<value_type>;
			constexpr auto lo = Bits{value_type{0.5}}.uintval();
			constexpr auto hi = Bits{value_type{8}}.uintval();
			if (Bits(num).uintval() - lo < hi - lo)
			{
				const double x = static_cast<double>(num);
				const auto raw = _internal::support::fp::FPBits<double>(x).uintval();
				return _internal::impl::gamma_central<true, value_type>(x, raw);
			}
		}

		if constexpr (_internal::cpp::is_same_v<value_type, float>)
		{
			return _internal::impl::lgamma_float_impl(num);
		}
#if defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT80) || defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT128)
		else if constexpr (_internal::cpp::is_same_v<value_type, long double>)
		{
			return _internal::impl::ExtendedGamma<value_type>::template evaluate<true>(num);
		}
#endif
		else
		{
			return static_cast<value_type>(_internal::impl::lgamma_double_impl(static_cast<double>(num)));
		}
	}

	/**
	 * \brief Computes the log of the absolute value of gamma after converting an integer to double.
	 * \tparam Integer Integer type of the argument.
	 * \param num Integer argument of the gamma function.
	 * \return The natural logarithm of the absolute value of ccm::tgamma(num) as a double.
	 */
	template <typename Integer, _internal::cpp::enable_if_integral_t<Integer> = true>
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

CCM_END_NAMESPACE

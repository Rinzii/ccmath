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

#include "../../__internal/config/abi.hpp"
#include "../../__internal/cpp/limits.hpp"
#include "../../__internal/cpp/type_traits.hpp"
#include "../../__internal/math/misc/gamma_central.hpp"
#include "../../__internal/math/misc/gamma_double_impl.hpp"
#include "../../__internal/math/misc/gamma_extended.hpp"
#include "../../__internal/support/fp/range_result.hpp"
#include "__gamma/gamma_float_impl.hpp"

CCM_BEGIN_NAMESPACE
	/**
	 * \addtogroup misc
	 * \{
	 */

	/**
	 * \brief Evaluates the gamma function.
	 */
	template <typename T, _internal::cpp::enable_if_non_integral_t<T> = true>
	constexpr T tgamma(T num)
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
				return _internal::impl::gamma_central<false, value_type>(x, raw);
			}
		}

		if constexpr (_internal::cpp::is_same_v<value_type, float>)
		{
			return _internal::impl::gamma_float_impl(num);
		}
#if defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT80) || defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT128)
		else if constexpr (_internal::cpp::is_same_v<value_type, long double>)
		{
			return _internal::impl::ExtendedGamma<value_type>::template evaluate<false>(num);
		}
#endif
		else
		{
			return static_cast<value_type>(_internal::impl::gamma_double_impl(static_cast<double>(num)));
		}
	}

	/**
	 * \brief Evaluates the gamma function after converting an integer to double.
	 */
	template <typename Integer, _internal::cpp::enable_if_integral_t<Integer> = true>
	constexpr double tgamma(Integer num)
	{
		return ccm::tgamma<double>(static_cast<double>(num));
	}

	/**
	 * \brief Alias for the floating-point overload of ccm::tgamma.
	 */
	template <typename T, _internal::cpp::enable_if_non_integral_t<T> = true>
	constexpr T gamma(T num)
	{
		return ccm::tgamma(num);
	}

	/**
	 * \brief Alias for the integer overload of ccm::tgamma.
	 */
	template <typename Integer, _internal::cpp::enable_if_integral_t<Integer> = true>
	constexpr double gamma(Integer num)
	{
		return ccm::tgamma(num);
	}

	/**
	 * \brief Single-precision form of ccm::tgamma.
	 */
	constexpr float tgammaf(float num)
	{
		return ccm::tgamma<float>(num);
	}

	/**
	 * \brief Long double form of ccm::tgamma.
	 */
	constexpr long double tgammal(long double num)
	{
		return ccm::tgamma<long double>(num);
	}

	/**
	 * \}
	 */

CCM_END_NAMESPACE

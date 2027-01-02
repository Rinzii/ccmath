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
 * \file ccmath/math/hyper/asinh.hpp
 * \ingroup hyper
 * \brief Inverse hyperbolic sine.
 */

#pragma once

#include "../../__internal/config/abi.hpp"
#include "../../__internal/cpp/limits.hpp"
#include "../../__internal/cpp/type_traits.hpp"
#include "../../__internal/support/fp/range_result.hpp"
#include "../expo/log.hpp"
#include "../expo/log1p.hpp"
#include "../numbers.hpp"
#include "../power/sqrt.hpp"

CCM_BEGIN_NAMESPACE
	/**
	 * \addtogroup hyper
	 * \{
	 */

	/**
	 * \brief Computes the inverse hyperbolic sine.
	 * \tparam T Floating-point type of the argument and result.
	 * \param x Any real number.
	 * \return The unique real value whose hyperbolic sine is x.
	 */
	template <typename T, _internal::cpp::enable_if_floating_point_t<T> = true>
	constexpr T asinh(T x) noexcept
	{
		using Wide = _internal::cpp::common_type_t<T, double>;
		using Sign = _internal::types::Sign;
		const _internal::support::fp::FPBits<T> bits(x);
		if (bits.is_nan())
		{
			return _internal::support::fp::nan_from_inputs(x);
		}

		if (bits.is_zero())
		{
			return x;
		}

		const Wide a = bits.abs().get_val();
		if (bits.is_inf())
		{
			return x;
		}

		const auto toward_zero = bits.is_neg() ? Sign::POS : Sign::NEG;
		if (bits.get_exponent() < -(_internal::cpp::numeric_limits<T>::digits + 2) / 2)
		{
			return _internal::support::fp::round_with_small_correction(x, toward_zero);
		}

		// Rationalize near zero to avoid cancellation. For large a, use log(2a) since a*a can overflow.
		const Wide result = bits.get_exponent() > _internal::cpp::numeric_limits<T>::digits / 2 ? ccm::log(a) + numbers::ln2_v<Wide>
																								: ccm::log1p(a + a * a / (1 + ccm::sqrt(1 + a * a)));
		return static_cast<T>(bits.is_neg() ? -result : result);
	}

	/**
	 * \brief Computes the inverse hyperbolic sine after converting the argument to double.
	 * \tparam Integer Integral type of the argument.
	 * \param x Any real number.
	 * \return The unique real value whose hyperbolic sine is x.
	 */
	template <typename Integer, _internal::cpp::enable_if_integral_t<Integer> = true>
	constexpr double asinh(Integer x) noexcept
	{
		return ccm::asinh(static_cast<double>(x));
	}

	/**
	 * \brief Single-precision form of ccm::asinh.
	 * \param x Any real number.
	 * \return The unique real value whose hyperbolic sine is x.
	 */
	constexpr float asinhf(float x) noexcept
	{
		return ccm::asinh(x);
	}

	/**
	 * \brief Long double form of ccm::asinh.
	 * \param x Any real number.
	 * \return The unique real value whose hyperbolic sine is x.
	 */
	constexpr long double asinhl(long double x) noexcept
	{
		return ccm::asinh(x);
	}

	/**
	 * \}
	 */
CCM_END_NAMESPACE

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
 * \file ccmath/math/hyper/tanh.hpp
 * \ingroup hyper
 * \brief Hyperbolic tangent.
 */

#pragma once

#include "../../__internal/support/fp/range_result.hpp"
#include "../expo/__expm1/kernel.hpp"

#include <limits>
#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup hyper
	 * \{
	 */

	/**
	 * \brief Computes the hyperbolic tangent.
	 * \tparam T Floating-point type of the argument and result.
	 * \param x Any real number.
	 * \return A value between -1 and 1, inclusive.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T tanh(T x) noexcept
	{
		using Wide = std::common_type_t<T, double>;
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
			return bits.is_neg() ? T(-1) : T(1);
		}
		const auto toward_zero = bits.is_neg() ? Sign::POS : Sign::NEG;
		if (bits.get_exponent() < -(std::numeric_limits<T>::digits + 2) / 2)
		{
			return _internal::support::fp::round_with_small_correction(x, toward_zero);
		}
		if (a > (std::numeric_limits<T>::digits + 2) / 2)
		{
			return _internal::support::fp::round_with_small_correction(bits.is_neg() ? T(-1) : T(1), toward_zero);
		}
		const Wide u	  = _internal::gen::expm1_gen<Wide, true>(2 * a);
		const Wide result = a < 1 ? u / (u + 2) : 1 - 2 / (u + 2);
		return static_cast<T>(bits.is_neg() ? -result : result);
	}

	/**
	 * \brief Computes the hyperbolic tangent after converting the argument to double.
	 * \tparam Integer Integral type of the argument.
	 * \param x Any real number.
	 * \return A value between -1 and 1, inclusive.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double tanh(Integer x) noexcept
	{
		return ccm::tanh(static_cast<double>(x));
	}

	/**
	 * \brief Single-precision form of ccm::tanh.
	 * \param x Any real number.
	 * \return A value between -1 and 1, inclusive.
	 */
	constexpr float tanhf(float x) noexcept
	{
		return ccm::tanh(x);
	}

	/**
	 * \brief Long double form of ccm::tanh.
	 * \param x Any real number.
	 * \return A value between -1 and 1, inclusive.
	 */
	constexpr long double tanhl(long double x) noexcept
	{
		return ccm::tanh(x);
	}

	/**
	 * \}
	 */
} // namespace ccm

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
 * \file ccmath/math/hyper/atanh.hpp
 * \ingroup hyper
 * \brief Inverse hyperbolic tangent.
 */

#pragma once

#include "../../__internal/support/fp/range_result.hpp"
#include "../expo/log1p.hpp"

#include <limits>
#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup hyper
	 * \{
	 */

	/**
	 * \brief Computes the inverse hyperbolic tangent.
	 * \tparam T Floating-point type of the argument and result.
	 * \param x A number in [-1, 1].
	 * \return The inverse hyperbolic tangent, or NaN outside the domain.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T atanh(T x) noexcept
	{
		using Wide = std::common_type_t<T, double>;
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
		if (a > 1)
		{
			return _internal::support::fp::domain_error(-std::numeric_limits<T>::quiet_NaN());
		}
		if (a == 1)
		{
			_internal::support::fenv::set_errno_if_required(ERANGE);
			_internal::support::fenv::raise_except_if_required(CCM_FE_DIVBYZERO);
			return _internal::support::fp::FPBits<T>::inf(bits.sign()).get_val();
		}
		if (bits.get_exponent() < -(std::numeric_limits<T>::digits + 2) / 2)
		{
			return _internal::support::fp::round_with_small_correction(x, bits.sign());
		}
		const Wide result = ccm::log1p(2 * a / (1 - a)) / 2;
		return static_cast<T>(bits.is_neg() ? -result : result);
	}

	/**
	 * \brief Computes the inverse hyperbolic tangent after converting the argument to double.
	 * \tparam Integer Integral type of the argument.
	 * \param x A number in [-1, 1].
	 * \return The inverse hyperbolic tangent, or NaN outside the domain.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double atanh(Integer x) noexcept
	{
		return ccm::atanh(static_cast<double>(x));
	}

	/**
	 * \brief Single-precision form of ccm::atanh.
	 * \param x A number in [-1, 1].
	 * \return The inverse hyperbolic tangent, or NaN outside the domain.
	 */
	constexpr float atanhf(float x) noexcept
	{
		return ccm::atanh(x);
	}

	/**
	 * \brief Long double form of ccm::atanh.
	 * \param x A number in [-1, 1].
	 * \return The inverse hyperbolic tangent, or NaN outside the domain.
	 */
	constexpr long double atanhl(long double x) noexcept
	{
		return ccm::atanh(x);
	}

	/**
	 * \}
	 */
} // namespace ccm

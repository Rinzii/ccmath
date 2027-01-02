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
 * \file ccmath/math/hyper/acosh.hpp
 * \ingroup hyper
 * \brief Inverse hyperbolic cosine.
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
	 * \brief Computes the inverse hyperbolic cosine.
	 * \tparam T Floating-point type of the argument and result.
	 * \param x A number greater than or equal to 1.
	 * \return The nonnegative inverse hyperbolic cosine, or NaN below 1.
	 */
	template <typename T, _internal::cpp::enable_if_floating_point_t<T> = true>
	constexpr T acosh(T x) noexcept
	{
		using Wide = _internal::cpp::common_type_t<T, double>;
		const _internal::support::fp::FPBits<T> bits(x);
		if (bits.is_nan())
		{
			return _internal::support::fp::nan_from_inputs(x);
		}

		if (x < T(1))
		{
			return _internal::support::fp::domain_error(-_internal::cpp::numeric_limits<T>::quiet_NaN());
		}

		if (bits.is_inf() || x == T(1))
		{
			return bits.is_inf() ? x : T(0);
		}

		const Wide a = x;
		if (bits.get_exponent() > _internal::cpp::numeric_limits<T>::digits / 2)
		{
			return static_cast<T>(ccm::log(a) + numbers::ln2_v<Wide>);
		}

		const Wide t = a - 1;
		return static_cast<T>(ccm::log1p(t + ccm::sqrt(t * (a + 1))));
	}

	/**
	 * \brief Computes the inverse hyperbolic cosine after converting the argument to double.
	 * \tparam Integer Integral type of the argument.
	 * \param x A number greater than or equal to 1.
	 * \return The nonnegative inverse hyperbolic cosine, or NaN below 1.
	 */
	template <typename Integer, _internal::cpp::enable_if_integral_t<Integer> = true>
	constexpr double acosh(Integer x) noexcept
	{
		return ccm::acosh(static_cast<double>(x));
	}

	/**
	 * \brief Single-precision form of ccm::acosh.
	 * \param x A number greater than or equal to 1.
	 * \return The nonnegative inverse hyperbolic cosine, or NaN below 1.
	 */
	constexpr float acoshf(float x) noexcept
	{
		return ccm::acosh(x);
	}

	/**
	 * \brief Long double form of ccm::acosh.
	 * \param x A number greater than or equal to 1.
	 * \return The nonnegative inverse hyperbolic cosine, or NaN below 1.
	 */
	constexpr long double acoshl(long double x) noexcept
	{
		return ccm::acosh(x);
	}

	/**
	 * \}
	 */
CCM_END_NAMESPACE

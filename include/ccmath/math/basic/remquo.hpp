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
 * \file ccmath/math/basic/remquo.hpp
 * \ingroup basic
 * \brief Floating-point remainders and signed low bits of the quotient.
 */

#pragma once

#include "ccmath/__internal/support/cmath_result.hpp"
#include "ccmath/math/basic/__remquo/kernel.hpp"

#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup basic
	 * \{
	 */

	/**
	 * \brief Computes the remainder and records low bits of the nearest integer quotient.
	 * \tparam T Floating-point type of the dividend, divisor, and remainder.
	 * \param x Dividend.
	 * \param y Divisor.
	 * \param quo Pointer to an int that receives signed low bits of the rounded quotient.
	 * \return The remainder with quotient ties rounded to even or NaN for an infinite dividend or zero divisor.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T remquo(T x, T y, int * quo)
	{
		return _internal::gen::remquo_gen<T>(x, y, quo);
	}

	/**
	 * \brief Computes the remainder and quotient bits after conversion to a common floating-point type.
	 * \tparam Arithmetic1 Arithmetic type of the dividend.
	 * \tparam Arithmetic2 Arithmetic type of the divisor.
	 * \param x Dividend.
	 * \param y Divisor.
	 * \param quo Pointer to an int that receives signed low bits of the rounded quotient.
	 * \return The remainder in the common floating-point type.
	 */
	template <typename Arithmetic1, typename Arithmetic2, _internal::support::enable_if_arithmetic_t<Arithmetic1, Arithmetic2> = true>
	constexpr auto remquo(Arithmetic1 x, Arithmetic2 y, int * quo) -> _internal::support::cmath_result_t<Arithmetic1, Arithmetic2>
	{
		using shared_type = _internal::support::cmath_result_t<Arithmetic1, Arithmetic2>;
		return ccm::remquo<shared_type>(static_cast<shared_type>(x), static_cast<shared_type>(y), quo);
	}

	/**
	 * \brief Single-precision form of ccm::remquo.
	 * \param x Dividend.
	 * \param y Divisor.
	 * \param quo Pointer to an int that receives signed low bits of the rounded quotient.
	 * \return The remainder as a float.
	 */
	constexpr float remquof(float x, float y, int * quo)
	{
		return ccm::remquo<float>(x, y, quo);
	}

	/**
	 * \brief Long double form of ccm::remquo.
	 * \param x Dividend.
	 * \param y Divisor.
	 * \param quo Pointer to an int that receives signed low bits of the rounded quotient.
	 * \return The remainder as a long double.
	 *
	 * \note Runtime evaluation converts both arguments to double.
	 */
	constexpr long double remquol(long double x, long double y, int * quo)
	{
		if (_internal::support::is_constant_evaluated())
		{
			return ccm::remquo<long double>(x, y, quo);
		}

		// TODO(IanP): Implement remquol.
		// Currently, due to technical issues, the long double version of remquo is not implemented.
		// For now, we will cast the long double variables to a double and call the double version of remquo.
		// ReSharper disable once CppRedundantCastExpression
		return static_cast<long double>(ccm::remquo<double>(static_cast<double>(x), static_cast<double>(y), quo));
	}

	/**
	 * \}
	 */

} // namespace ccm

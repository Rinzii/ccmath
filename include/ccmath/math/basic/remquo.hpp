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

#include "../../__internal/predef/attributes/always_inline.hpp"
#include "../../__internal/support/cmath_result.hpp"
#include "__fmod/fmod_impl.hpp"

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
	CCM_ALWAYS_INLINE constexpr T remquo(T x, T y, int * quo)
	{
		return _internal::impl::remainder_kernel<true>(x, y, quo);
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
	template <typename Arithmetic1, typename Arithmetic2>
	constexpr auto remquo(Arithmetic1 x, Arithmetic2 y, int * quo) -> _internal::support::cmath_result_t<Arithmetic1, Arithmetic2>
	{
		using shared_type = _internal::support::cmath_result_t<Arithmetic1, Arithmetic2>;
		return ccm::remquo<shared_type>(_internal::support::cmath_promote<shared_type>(x), _internal::support::cmath_promote<shared_type>(y), quo);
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
	 */
	constexpr long double remquol(long double x, long double y, int * quo)
	{
		return ccm::remquo<long double>(x, y, quo);
	}

	/**
	 * \}
	 */

} // namespace ccm

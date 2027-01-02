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
 * \file ccmath/math/fmanip/ilogb.hpp
 * \ingroup fmanip
 * \brief Binary exponents as integers.
 */

#pragma once

#include "../../__internal/config/abi.hpp"
#include "../../__internal/cpp/type_traits.hpp"
#include "../../__internal/math/fmanip/ilogb_impl.hpp"

#include <climits>

CCM_BEGIN_NAMESPACE
	/**
	 * \addtogroup fmanip
	 * \{
	 */

	/**
	 * \brief Result for either zero (\c FP_ILOGB0 by default, \c INT_MIN in deterministic mode).
	 */
	inline constexpr int ilogb_zero = _internal::impl::fp_ilogb0;

	/**
	 * \brief Result for NaNs (\c FP_ILOGBNAN by default, \c INT_MIN in deterministic mode).
	 */
	inline constexpr int ilogb_nan = _internal::impl::fp_ilogbnan;

	/**
	 * \brief Result for either infinity, always \c INT_MAX.
	 */
	inline constexpr int ilogb_infinite = INT_MAX;

	/**
	 * \brief Extracts the binary exponent as an integer.
	 * \tparam T Floating-point type of the argument.
	 * \param num Value to decompose.
	 * \return The unbiased exponent for finite nonzero inputs, \c ccm::ilogb_zero for either zero,
	 *         \c ccm::ilogb_infinite for either infinity, or \c ccm::ilogb_nan for NaN.
	 *         With \c CCM_CONFIG_DETERMINISTIC defined, zero and NaN both give \c INT_MIN.
	 *         Otherwise their results match \c FP_ILOGB0 and \c FP_ILOGBNAN, respectively.
	 */
	template <typename T, _internal::cpp::enable_if_floating_point_t<T> = true>
	constexpr int ilogb(T num) noexcept
	{
		return _internal::impl::ilogb_impl(num);
	}

	/**
	 * \brief Extracts the binary exponent after converting an integer to double.
	 * \tparam Integer Integer type of the input.
	 * \param num Integer to decompose.
	 * \return The exponent of the converted value or \c ccm::ilogb_zero for zero.
	 */
	template <typename Integer, _internal::cpp::enable_if_integral_t<Integer> = true>
	constexpr int ilogb(Integer num) noexcept
	{
		return ccm::ilogb(static_cast<double>(num));
	}

	/**
	 * \brief Single-precision form of ccm::ilogb.
	 * \param num Value to decompose.
	 * \return The same value as \c ccm::ilogb(num).
	 */
	constexpr int ilogbf(float num) noexcept
	{
		return ilogb(num);
	}

	/**
	 * \brief Long double form of ccm::ilogb.
	 * \param num Value to decompose.
	 * \return The same value as \c ccm::ilogb(num).
	 */
	constexpr int ilogbl(long double num) noexcept
	{
		return ilogb(num);
	}

	/**
	 * \}
	 */

CCM_END_NAMESPACE

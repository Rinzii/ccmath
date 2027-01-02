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
 * \file ccmath/math/compare/fpclassify.hpp
 * \ingroup compare
 * \brief Classification by floating-point category.
 */

#pragma once

#include "../../__internal/config/abi.hpp"
#include "../../__internal/cpp/type_traits.hpp"
#include "../../__internal/support/fp/fp_bits.hpp"
#include "__fpclassify/platform_codes.hpp"

CCM_BEGIN_NAMESPACE
	/**
	 * \addtogroup compare
	 * \{
	 */

	/**
	 * \brief NaN classification code (\c FP_NAN by default, \c 0 in deterministic mode).
	 */
	inline constexpr int fp_nan = _internal::impl::floating_point_defines::eFP_NAN;

	/**
	 * \brief Classification code for either infinity (\c FP_INFINITE by default, \c 1 in deterministic mode).
	 */
	inline constexpr int fp_infinite = _internal::impl::floating_point_defines::eFP_INFINITE;

	/**
	 * \brief Classification code for either zero (\c FP_ZERO by default, \c 2 in deterministic mode).
	 */
	inline constexpr int fp_zero = _internal::impl::floating_point_defines::eFP_ZERO;

	/**
	 * \brief Subnormal classification code (\c FP_SUBNORMAL by default, \c 3 in deterministic mode).
	 */
	inline constexpr int fp_subnormal = _internal::impl::floating_point_defines::eFP_SUBNORMAL;

	/**
	 * \brief Normal classification code (\c FP_NORMAL by default, \c 4 in deterministic mode).
	 */
	inline constexpr int fp_normal = _internal::impl::floating_point_defines::eFP_NORMAL;

	/**
	 * \brief Identifies the floating-point category of a value.
	 * \tparam T Floating-point type of the argument.
	 * \param num Value to classify.
	 * \return One of \c ccm::fp_nan, \c ccm::fp_infinite, \c ccm::fp_zero, \c ccm::fp_subnormal, or \c ccm::fp_normal.
	 *         With \c CCM_CONFIG_DETERMINISTIC defined, the codes are fixed. Otherwise they match the platform macros.
	 */
	template <typename T, _internal::cpp::enable_if_floating_point_t<T> = true>
	constexpr int fpclassify(T num)
	{
		const _internal::support::fp::FPBits<T> bits(num);
		if (bits.is_normal())
		{
			return fp_normal;
		}

		if (!bits.is_finite())
		{
			return bits.is_inf() ? fp_infinite : fp_nan;
		}

		return bits.is_zero() ? fp_zero : fp_subnormal;
	}

	/**
	 * \brief Classifies an integer after conversion to double.
	 * \tparam Integer Integer type of the argument.
	 * \param num Integer to classify.
	 * \return \c ccm::fp_zero if \p num is zero or \c ccm::fp_normal otherwise.
	 */
	template <typename Integer, _internal::cpp::enable_if_integral_t<Integer> = true>
	constexpr int fpclassify(Integer num)
	{
		return ccm::fpclassify(static_cast<double>(num));
	}

	/**
	 * \}
	 */

CCM_END_NAMESPACE

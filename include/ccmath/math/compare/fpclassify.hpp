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

#include "../../__internal/support/fp/fp_bits.hpp"
#include "__fpclassify/platform_codes.hpp"

#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup compare
	 * \{
	 */

	/**
	 * \brief Identifies the floating-point category of a value.
	 * \tparam T Floating-point type of the argument.
	 * \param num Value to classify.
	 * \return The platform code for zero, a subnormal, a normal value, infinity, or NaN.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr int fpclassify(T num)
	{
		using Codes = _internal::impl::floating_point_defines;
		const _internal::support::fp::FPBits<T> bits(num);
		if (bits.is_normal())
		{
			return Codes::eFP_NORMAL;
		}

		if (!bits.is_finite())
		{
			return bits.is_inf() ? Codes::eFP_INFINITE : Codes::eFP_NAN;
		}

		return bits.is_zero() ? Codes::eFP_ZERO : Codes::eFP_SUBNORMAL;
	}

	/**
	 * \brief Classifies an integer after conversion to double.
	 * \tparam Integer Integer type of the argument.
	 * \param num Integer to classify.
	 * \return The code for zero if num is zero or the code for a normal value otherwise.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr int fpclassify(Integer num)
	{
		return ccm::fpclassify(static_cast<double>(num));
	}

	/**
	 * \}
	 */

} // namespace ccm

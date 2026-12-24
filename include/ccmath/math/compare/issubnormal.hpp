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
 * \file ccmath/math/compare/issubnormal.hpp
 * \ingroup compare
 * \brief Classification of subnormal floating-point values.
 */

#pragma once

#include "__issubnormal/policy.hpp"

#include <type_traits>

// The names are parenthesized so that an issubnormal macro from <math.h> (C23, glibc) cannot expand here.

namespace ccm
{
	/**
	 * \addtogroup compare
	 * \{
	 */

	/**
	 * \brief Tests whether a float is subnormal.
	 * \param x Value to classify. It is classified by its encoding and never compared as a value,
	 *          so a signaling NaN leaves errno and the exception flags unchanged.
	 * \return true if 0 < |x| < std::numeric_limits<float>::min(), false for zeros, normal values, infinities and NaNs.
	 * \note If <math.h> defines issubnormal as a macro, call the function as \c (ccm::issubnormal)(x).
	 */
	constexpr bool(issubnormal)(const float & x) noexcept
	{
		return _internal::issubnormal_impl(x);
	}

	/**
	 * \brief Tests whether a double is subnormal.
	 * \param x Value to classify. It is classified by its encoding and never compared as a value,
	 *          so a signaling NaN leaves errno and the exception flags unchanged.
	 * \return true if 0 < |x| < std::numeric_limits<double>::min(), false for zeros, normal values, infinities and NaNs.
	 * \note If <math.h> defines issubnormal as a macro, call the function as \c (ccm::issubnormal)(x).
	 */
	constexpr bool(issubnormal)(const double & x) noexcept
	{
		return _internal::issubnormal_impl(x);
	}

	/**
	 * \brief Tests whether an integer is subnormal after conversion to double.
	 * \tparam Integer Integer type of the argument.
	 * \param x Integer to test.
	 * \return false for every integer.
	 * \note Converting an integer to double gives zero or a value of magnitude at least 1, and neither is subnormal.
	 *       The argument is not converted, so a large integer does not raise FE_INEXACT.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr bool(issubnormal)([[maybe_unused]] Integer x) noexcept
	{
		return false;
	}

	/**
	 * \}
	 */

} // namespace ccm

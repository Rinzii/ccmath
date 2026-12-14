/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#pragma once

#include "ccmath/__internal/support/multiply_add.hpp"

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::support
{

	// Helpers to evaluate polynomials using Horner's Scheme.
	//
	// With polyeval(x, a_0, a_1, ..., a_n) = a_n * x^n + ... + a_1 * x + a_0, we
	// evaluated it as:  a_0 + x * (a_1 + x * ( ... (a_(n-1) + x * a_n) ... ) ) ).
	// We will use FMA instructions if available.
	// Example: to evaluate x^3 + 2*x^2 + 3*x + 4, call
	//   polyeval( x, 4.0, 3.0, 2.0, 1.0 )
	// Code borrowed from LLVM

	template <typename T>
	constexpr T polyeval(T /*unused*/, T a0)
	{
		return a0;
	}

	template <typename T>
	constexpr T polyeval(T x, T a0, T a1)
	{
		return multiply_add(x, a1, a0);
	}

	template <typename T>
	constexpr T polyeval(T x, T a0, T a1, T a2)
	{
		return multiply_add(x, multiply_add(x, a2, a1), a0);
	}

	// Peel three Horner steps per call to pass the remaining coefficients fewer times.
	template <typename T, typename... Ts>
	constexpr T polyeval(T x, T a0, T a1, T a2, T a3, Ts... tail)
	{
		return multiply_add(x, multiply_add(x, multiply_add(x, polyeval(x, a3, tail...), a2), a1), a0);
	}

	struct fp_helpers
	{};

} // namespace ccm::_internal::support

/// \endcond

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

#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/math/fmanip/__frexp/builtin.hpp"
#include "ccmath/math/fmanip/__frexp/kernel.hpp"
#include "ccmath/math/fmanip/__frexp/policy.hpp"

#include <type_traits>

namespace ccm
{

	/**
	 * \brief Decomposes a floating-point value into a normalized fraction and a base-2 exponent.
	 * \tparam T Floating-point type.
	 * \param x Floating-point value to decompose.
	 * \param exp Pointer that receives the extracted exponent.
	 * \return Normalized fraction in the range [-1, -0.5) or [0.5, 1), or zero when x is zero.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T frexp(T x, int * exp)
	{
		if constexpr (_internal::builtin::has_constexpr_frexp<T>)
		{
			return _internal::builtin::frexp_ct(x, exp);
		}
		else
		{
			if (_internal::support::is_constant_evaluated())
			{
				return _internal::gen::frexp_gen(x, *exp);
			}

			return _internal::rt::frexp_rt(x, *exp);
		}
	}

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T frexp(T x, int & exp)
	{
		return ccm::frexp(x, &exp);
	}

	/**
	 * \brief Decomposes a float into a normalized fraction and a base-2 exponent.
	 * \param x Floating-point value to decompose.
	 * \param exp Pointer that receives the extracted exponent.
	 * \return Normalized fraction for x.
	 */
	constexpr float frexpf(float x, int * exp)
	{
		return frexp(x, exp);
	}

	constexpr float frexpf(float x, int & exp)
	{
		return frexpf(x, &exp);
	}

	/**
	 * \brief Decomposes a long double into a normalized fraction and a base-2 exponent.
	 * \param x Floating-point value to decompose.
	 * \param exp Pointer that receives the extracted exponent.
	 * \return Normalized fraction for x.
	 */
	constexpr long double frexpl(long double x, int * exp)
	{
		return frexp(x, exp);
	}

	constexpr long double frexpl(long double x, int & exp)
	{
		return frexpl(x, &exp);
	}

} // namespace ccm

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

#include "../config/abi.hpp"
#include "../cpp/cstdint.hpp"
#include "multiply_add.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace support
	{
		// Adapted from LLVM. Horner's method takes the constant term first here.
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

		template <typename T, cpp::size_t N>
		[[nodiscard]] constexpr T polyeval(T x, const T (&coeffs)[N])
		{
			T value = coeffs[N - 1];
			for (cpp::size_t i = N - 1; i > 0; --i)
			{
				value = multiply_add(x, value, coeffs[i - 1]);
			}

			return value;
		}

		struct fp_helpers
		{};
	} // namespace support

CCM_END_INTERNAL_NAMESPACE

/// \endcond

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

#include "ccmath/__internal/predef/unlikely.hpp"
#include "ccmath/__internal/support/fenv/fenv_support.hpp"
#include "ccmath/__internal/support/fp/fp_bits.hpp"
#include "ccmath/math/basic/__fmod/fmod_impl.hpp"

#include <limits>
#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::gen
{

	template <typename T>
	constexpr T fmod_gen(T x, T y) noexcept
	{
		// Special edge cases for floating-point types.
		if constexpr (std::numeric_limits<T>::is_iec559)
		{
			using FPBits_t = typename support::fp::FPBits<T>;
			const FPBits_t x_bits(x);
			const FPBits_t y_bits(y);

			// A quiet NaN takes precedence over a zero dividend in constant evaluation.
			if (support::is_constant_evaluated() && y_bits.is_nan())
			{
				return FPBits_t::quiet_nan().get_val();
			}

			// If x is ±0 and y is not zero, ±0 is returned.
			if (CCM_UNLIKELY(x_bits.is_zero() && !y_bits.is_zero()))
			{
				// The standard specifies that plus or minus 0 is returned depending on the sign of x.
				return x;
			}

			// If x is ±∞ and y is not NaN OR if y is ±0 and x is not NaN, -NaN is returned
			if (CCM_UNLIKELY((x_bits.is_inf() && !y_bits.is_nan()) || (y_bits.is_zero() && !x_bits.is_nan())))
			{
				if (support::is_constant_evaluated())
				{
					support::fenv::set_errno_if_required(EDOM);
				}

				return -std::numeric_limits<T>::quiet_NaN();
			}

			// If y is ±∞ and x is finite, x is returned.
			if (CCM_UNLIKELY(y_bits.is_inf() && x_bits.is_finite()))
			{
				return x;
			}

			// If either argument is NaN, NaN is returned.
			if (CCM_UNLIKELY(x_bits.is_nan() || y_bits.is_nan()))
			{
				// Same problem as before, but this time all major compilers return a positive NaN.
				return std::numeric_limits<T>::quiet_NaN();
			}
		}

		if constexpr (std::numeric_limits<T>::digits > std::numeric_limits<double>::digits)
		{
			if (support::is_constant_evaluated())
			{
				// ReSharper disable once CppRedundantQualifier
				return _internal::impl::wide_remainder(x, y, nullptr);
			}
		}

		// Exact, magnitude-independent reduction over FPBits that gives the same result in every
		// rounding mode. long double reduces through the double kernel, matching the fmodl and
		// remquol convention.
		if constexpr (std::is_same_v<T, float>)
		{
			return _internal::fmod(x, y);
		}
		else
		{
			// ReSharper disable once CppRedundantQualifier
			return static_cast<T>(_internal::fmod(static_cast<double>(x), static_cast<double>(y)));
		}
	}

} // namespace ccm::_internal::gen

/// \endcond

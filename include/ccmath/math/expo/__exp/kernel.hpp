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

#include "ccmath/__internal/math/expo/exp_double_impl.hpp"
#include "ccmath/__internal/math/expo/exp_float_impl.hpp"
#include "ccmath/__internal/support/helpers/internal_ldexp.hpp"
#include "ccmath/math/numbers.hpp"

#include <limits>
#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::gen
{

	// Keep the power of two in the result type when exp(x) is outside the normal binary64 range.
	template <typename T>
	constexpr T exp_wide_range(T x) noexcept
	{
		using Limits = std::numeric_limits<T>;
		if (x >= T(Limits::max_exponent))
		{
			return support::fp::constant_overflow<T>();
		}

		if (x <= T(Limits::min_exponent - Limits::digits))
		{
			return support::fp::constant_underflow<T>();
		}

		// The high part of ln(2) times k is exact. The low part is ln(2) minus that high part.
		constexpr T ln2_hi = T(0x1.62e42fefa0000p-1L);
		constexpr T ln2_lo = T(0x1.cf79abc9e3b39803f2f6af40f3432673p-40L);
		const int k		   = static_cast<int>(x * numbers::log2e_v<T> + (x < T(0) ? T(-0.5) : T(0.5)));
		const T r		   = (x - T(k) * ln2_hi) - T(k) * ln2_lo;

		// For |r| <= ln(2)/2, evaluate the exponential series before applying the full exponent.
		T factor = T(1);
		for (int n = Limits::digits / 4 + 4; n > 0; --n)
		{
			factor = T(1) + r * factor / T(n);
		}

		const T result = support::helpers::constexpr_ldexp(factor, k);
		if (support::fp::FPBits<T>(result).is_subnormal())
		{
			support::fenv::set_errno_if_required(ERANGE);
		}

		return result;
	}

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T exp_gen(T num) noexcept // NOLINT(bugprone-exception-escape)
	{
		if constexpr (std::is_same_v<T, float>)
		{
			return _internal::impl::exp_float_impl(num);
		}
		else if constexpr (std::is_same_v<T, double>)
		{
			return _internal::impl::exp_double_impl(num);
		}
		else
		{
			if constexpr (std::numeric_limits<T>::max_exponent > std::numeric_limits<double>::max_exponent)
			{
				if (support::is_constant_evaluated() && (num < T(-700) || num > T(700)) && support::fp::FPBits<T>(num).is_finite())
				{
					return exp_wide_range(num);
				}
			}

			return static_cast<T>(_internal::impl::exp_double_impl(static_cast<double>(num)));
		}
	}

} // namespace ccm::_internal::gen

/// \endcond

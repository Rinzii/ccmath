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

#include "ccmath/__internal/math/misc/gamma_double_impl.hpp"
#include "ccmath/__internal/support/helpers/internal_ldexp.hpp"
#include "ccmath/math/misc/__gamma/gamma_float_impl.hpp"
#include "ccmath/math/nearest/__trunc/kernel.hpp"
#include "ccmath/math/numbers.hpp"

#include <limits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal
{

	constexpr float gamma_float(float x) noexcept
	{
		return impl::gamma_float_impl(x);
	}

	constexpr double gamma_double(double x) noexcept
	{
		return impl::gamma_double_impl(x);
	}

	// The binary64 gamma kernel supplies the reduced value, not the range decision.
	template <typename T>
	constexpr T gamma_wide(T x) noexcept
	{
		const support::fp::FPBits<T> bits(x);
		const T magnitude = bits.abs().get_val();
		if (!bits.is_finite() || bits.is_zero())
		{
			return static_cast<T>(gamma_double(static_cast<double>(x)));
		}

		if (magnitude < std::numeric_limits<double>::min())
		{
			if (magnitude <= std::numeric_limits<T>::min() / T(4))
			{
				return support::fp::constant_overflow<T>(bits.sign());
			}

			return T(1) / x;
		}

		if (magnitude < T(1800))
		{
			const int n = static_cast<int>(x);
			const T f	= x - T(n);
			if (x < T(0) && f == T(0))
			{
				support::fenv::set_errno_if_required(EDOM);
				return support::fp::FPBits<T>::quiet_nan().get_val();
			}

			if (magnitude >= T(160) || (x < T(0) && static_cast<double>(x) == gen::trunc_gen(static_cast<double>(x))))
			{
				const T reduced = (x > T(0) ? T(1) : T(2)) + f;

				// Gamma(3/2) is sqrt(pi)/2, so half-integers need no binary64 approximation.
				const T seed = reduced == T(1.5) ? T(0.5) / numbers::inv_sqrtpi_v<T> : static_cast<T>(gamma_double(static_cast<double>(reduced)));
				if (x > T(0))
				{
					// Last binary128 input with finite gamma. It rounds to the last finite input for binary80 as well.
					constexpr T last_finite = T(0x6.db8c603359a971081bc4a2e9dfdp+8L);
					if (x > last_finite)
					{
						return support::fp::constant_overflow<T>();
					}

					T value = seed * T(0x1p-512L);
					for (int j = 1; j < n; ++j)
					{
						value *= f + T(j);
					}

					// The input cutoff rules out overflow even if the reduced approximation rounds high.
					return value >= std::numeric_limits<T>::max() * T(0x1p-512L) ? std::numeric_limits<T>::max() : value * T(0x1p512L);
				}

				T value = (seed * T(0x1p512L)) * T(0x1p512L) / (T(1) + f);
				for (int j = 0; j >= n; --j)
				{
					value /= f + T(j);
				}

				// Scale back once so the recurrence never divides a rounded subnormal.
				const T result = support::helpers::constexpr_ldexp(value, -1024);
				if (support::fp::FPBits<T>(result).is_subnormal())
				{
					support::fenv::set_errno_if_required(ERANGE);
				}
				return result;
			}
		}

		if (magnitude >= T(1800))
		{
			// 1799! exceeds 2^16860, and a noninteger binary128 input here is at least 2^-102 from a pole.
			if (x > T(0))
			{
				return support::fp::constant_overflow<T>();
			}

			const T integer = gen::trunc_gen(x);
			if (integer == x)
			{
				support::fenv::set_errno_if_required(EDOM);
				return support::fp::FPBits<T>::quiet_nan().get_val();
			}

			const bool odd = integer / T(2) != gen::trunc_gen(integer / T(2));
			return support::fp::constant_underflow<T>(odd ? types::Sign::POS : types::Sign::NEG);
		}

		return static_cast<T>(gamma_double(static_cast<double>(x)));
	}

} // namespace ccm::_internal

/// \endcond

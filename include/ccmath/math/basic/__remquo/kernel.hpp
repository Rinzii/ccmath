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

#include "../../../__internal/config/platform/darwin.hpp" // IWYU pragma: keep
#include "../../../__internal/config/type_support.hpp"	  // IWYU pragma: keep
#include "../../../__internal/predef/unlikely.hpp"		  // IWYU pragma: keep
#include "../../../__internal/support/fenv/fenv_support.hpp"
#include "../../../__internal/support/fp/fp_bits.hpp"
#include "../../../__internal/support/fp/range_result.hpp"
#include "../../../__internal/support/is_constant_evaluated.hpp"
#include "../__fmod/fmod_impl.hpp"
#include "../__fmod/kernel.hpp"
#include "../__fmod/policy.hpp"

#include <cerrno>
#include <limits>
#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::gen
{

	template <typename T>
	constexpr bool use_builtin_remainder([[maybe_unused]] T x, [[maybe_unused]] T y) noexcept
	{
#if defined(CCM_TARGET_PLATFORM_APPLE) && defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT80)
		if constexpr (std::is_same_v<T, long double>)
		{
			using Bits = support::fp::FPBits<T>;
			const Bits dividend(x);
			const Bits divisor(y);
			if (dividend.is_finite() && !divisor.is_zero())
			{
				return !divisor.is_subnormal() && dividend.get_exponent() - divisor.get_exponent() < Bits::fraction_length;
			}
		}
#endif

#if defined(_WIN32)
		if constexpr (std::numeric_limits<T>::digits == std::numeric_limits<double>::digits)
		{
			using Bits = support::fp::FPBits<T>;
			const Bits dividend(x);
			const Bits divisor(y);
			if (dividend.is_finite() && !divisor.is_zero())
			{
				return divisor.get_biased_exponent() >= 2;
			}
		}
#endif

#if defined(__GLIBC__)
		if constexpr (std::is_same_v<T, double>)
		{
			using Bits = support::fp::FPBits<T>;
			const Bits dividend(x);
			const Bits divisor(y);
			if (dividend.is_finite() && !divisor.is_zero())
			{
				constexpr int reciprocal_reduction_gap = 21;
				return !divisor.is_subnormal() && dividend.get_exponent() - divisor.get_exponent() < reciprocal_reduction_gap;
			}
		}
#endif

		return true;
	}

	template <typename T>
	constexpr T preserve_remainder_zero(T remainder, T dividend)
	{
		using Bits = support::fp::FPBits<T>;
		return Bits(remainder).is_zero() ? Bits::zero(Bits(dividend).sign()).get_val() : remainder;
	}

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T remquo_gen(T x, T y, int * quo)
	{
		using Bits = support::fp::FPBits<T>;
		const Bits x_bits{x};
		const Bits y_bits{y};
		if (CCM_UNLIKELY(!x_bits.is_finite() || y_bits.is_nan() || y_bits.is_zero()))
		{
			if constexpr (support::fp::deterministic_math)
			{
				*quo = 0;
				return remainder_nan(x, y);
			}
			else if (!support::is_constant_evaluated())
			{
				return (x * y) / (x * y);
			}
			else
			{
				if (!x_bits.is_nan() && !y_bits.is_nan())
				{
					support::fenv::set_errno_if_required(EDOM);
				}

				return Bits::quiet_nan().get_val();
			}
		}

		if constexpr (std::numeric_limits<T>::digits > std::numeric_limits<double>::digits)
		{
			return _internal::impl::wide_remainder(x, y, quo);
		}
		else
		{
			const bool negative_quotient = x_bits.is_neg() != y_bits.is_neg();
			x							 = x_bits.abs().get_val();
			y							 = y_bits.abs().get_val();
			if (CCM_UNLIKELY(x == y))
			{
				*quo = negative_quotient ? -1 : 1;
				return Bits::zero(x_bits.sign()).get_val();
			}

			if (y <= std::numeric_limits<T>::max() / 8)
			{
				x = _internal::impl::fmod_impl_check(x, 8 * y);
			}

			int computed_quotient = 0;
			if (y <= std::numeric_limits<T>::max() / 4 && x >= 4 * y)
			{
				x -= 4 * y;
				computed_quotient += 4;
			}

			if (y <= std::numeric_limits<T>::max() / 2 && x >= 2 * y)
			{
				x -= 2 * y;
				computed_quotient += 2;
			}

			if (y < 2 * std::numeric_limits<T>::min())
			{
				if (x + x > y)
				{
					x -= y;
					++computed_quotient;

					if (x + x >= y)
					{
						x -= y;
						++computed_quotient;
					}
				}
			}
			else
			{
				const T y_half = y / 2;
				if (x > y_half)
				{
					x -= y;
					++computed_quotient;

					if (x >= y_half)
					{
						x -= y;
						++computed_quotient;
					}
				}
			}

			*quo = negative_quotient ? -computed_quotient : computed_quotient;

			// Make sure that the correct sign of zero results in round down mode.
			if (x == 0)
			{
				x = 0;
			}

			if (x_bits.is_neg())
			{
				x = -x;
			}

			return x;
		}
	}

} // namespace ccm::_internal::gen

/// \endcond

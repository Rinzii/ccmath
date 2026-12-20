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

#include "../../../__internal/predef/unlikely.hpp"
#include "../../../__internal/support/bits.hpp"
#include "../../../__internal/support/fenv/fenv_support.hpp"
#include "../../../__internal/support/fenv/rounding_mode.hpp"
#include "../../../__internal/support/fp/fp_bits.hpp"
#include "builtin.hpp"
#include "kernel.hpp"

#include <cstdint>
#include <limits>
#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T>
	[[nodiscard]] constexpr bool is_pow_underflow_midpoint(T base, T exp) noexcept
	{
		using Bits						 = support::fp::FPBits<T>;
		constexpr int fraction_bits		 = Bits::fraction_length;
		constexpr std::uint64_t midpoint = std::numeric_limits<T>::digits + 1 - std::numeric_limits<T>::min_exponent;
		static_assert(std::numeric_limits<T>::digits <= std::numeric_limits<double>::digits);

		const Bits x(base);
		const auto mantissa = x.get_explicit_mantissa();
		if (!support::has_single_bit(mantissa) || !x.is_finite())
		{
			return false;
		}

		const Bits y(exp);
		const int shift = fraction_bits - y.get_exponent();
		if (shift < 0 || shift > fraction_bits || (x.is_neg() && !gen::impl::internal::impl::is_integer(static_cast<double>(exp))))
		{
			return false;
		}

		const int scale		= x.get_explicit_exponent() - fraction_bits + support::countr_zero(mantissa);
		const int magnitude = y.is_neg() ? scale : -scale;
		return magnitude > 0 && static_cast<std::uint64_t>(magnitude) * y.get_explicit_mantissa() == (midpoint << shift);
	}

	template <typename T>
	[[nodiscard]] constexpr bool pow_needs_generic_kernel([[maybe_unused]] T base, [[maybe_unused]] T exp) noexcept
	{
#ifndef _WIN32
		return false;
#else
		if constexpr (std::numeric_limits<T>::digits == std::numeric_limits<double>::digits)
		{
			return gen::impl::internal::impl::is_pow_near_one(static_cast<double>(base), static_cast<double>(exp)) ||
				   is_pow_underflow_midpoint(static_cast<double>(base), static_cast<double>(exp));
		}
		else if constexpr (std::is_same_v<T, float>)
		{
			return is_pow_underflow_midpoint(base, exp);
		}
		else
		{
			return false;
		}
#endif
	}

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	T pow_rt(T base, T exp)
	{
#ifndef CCM_CONFIG_ENFORCE_COMPILE_TIME_MATH
		if constexpr (builtin::has_runtime_pow<T> && (!std::is_same_v<T, double> || support::fenv::is_errno_enabled()))
		{
			if (CCM_UNLIKELY(!support::fenv::rounding_mode_is_round_to_nearest() || pow_needs_generic_kernel(base, exp)))
			{
				return gen::pow_gen<T>(base, exp);
			}

	#ifdef CCM_TYPES_LONG_DOUBLE_IS_FLOAT80
			if constexpr (std::is_same_v<T, long double>)
			{
				const support::fp::FPBits<T> bits(base);
				if (CCM_UNLIKELY(bits.is_inf() || bits.is_zero()))
				{
					return gen::pow_gen(base, exp);
				}
			}
	#endif

			return builtin::pow_rt(base, exp);
		}
#endif

		return gen::pow_gen<T>(base, exp);
	}

} // namespace ccm::_internal::rt

/// \endcond

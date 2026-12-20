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

#include "../../types/sign.hpp"
#include "../bit_cast.hpp"
#include "../fenv/fenv_support.hpp"
#include "../fenv/host_fenv.hpp"
#include "../fenv/rounding_mode.hpp"
#include "fp_bits.hpp"
#include "narrow_eval.hpp"

#include <cerrno>
#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::support::fp
{
#ifdef CCM_CONFIG_DETERMINISTIC
	inline constexpr bool deterministic_math = true;
#else
	inline constexpr bool deterministic_math = false;
#endif

	template <typename T>
	[[nodiscard]] constexpr bool is_deterministic_nan(T value) noexcept
	{
		return deterministic_math && FPBits<T>{value}.is_nan();
	}

	template <typename T, typename... Args>
	[[nodiscard]] constexpr T nan_from_inputs(T first, Args... rest) noexcept
	{
		using Bits = FPBits<T>;
		if ((Bits{first}.is_signaling_nan() || ... || FPBits<Args>{rest}.is_signaling_nan()))
		{
			fenv::raise_except_if_required(CCM_FE_INVALID);
		}

		auto nan		  = Bits::quiet_nan();
		const auto select = [&nan](auto value)
		{
			using Source = FPBits<decltype(value)>;
			static_assert(Source::fraction_length >= Bits::fraction_length);
			const Source bits(value);
			if (!bits.is_nan())
			{
				return false;
			}

			const auto fraction = bits.get_mantissa() >> (Source::fraction_length - Bits::fraction_length);
			nan					= Bits::quiet_nan(bits.sign(), static_cast<typename Bits::storage_type>(fraction));
			return true;
		};

		static_cast<void>((select(first) || ... || select(rest)));
		return nan.get_val();
	}

	template <typename T, typename... Args>
	[[nodiscard]] constexpr T deterministic_result(T value, [[maybe_unused]] Args... inputs) noexcept
	{
		if constexpr (deterministic_math && std::is_floating_point_v<T>)
		{
			if (FPBits<T>{value}.is_nan())
			{
				return nan_from_inputs(inputs...);
			}
		}

		return value;
	}

	template <typename T>
	[[nodiscard]] constexpr T round_with_small_correction(T x, types::Sign correction) noexcept
	{
		FPBits<T> bits(x);
		if (bits.is_zero())
		{
			return x;
		}

		const bool subnormal	  = bits.is_subnormal();
		const bool away_from_zero = bits.sign() == correction;
		int mode				  = fenv::get_rounding_mode();
		if (mode == (correction.is_neg() ? CCM_FE_DOWNWARD : CCM_FE_UPWARD) || (!away_from_zero && mode == CCM_FE_TOWARDZERO))
		{
			bits = bits.step_magnitude(away_from_zero);
		}

		// The largest subnormal can round up to the smallest normal and still signal underflow.
		if (subnormal || bits.get_biased_exponent() == 0)
		{
			fenv::set_errno_if_required(ERANGE);
			fenv::raise_except_if_required(CCM_FE_UNDERFLOW);
		}

		fenv::raise_except_if_required(CCM_FE_INEXACT);
		return bits.get_val();
	}

	// An x87 load can quiet a signaling NaN before its bits are inspected.
	template <typename T>
	[[nodiscard]] constexpr T trig_nonfinite_result(std::conditional_t<has_excess_precision<T>, const T &, T> x) noexcept
	{
		const FPBits<T> bits(bit_cast<typename FPBits<T>::storage_type>(x));
		if (bits.is_quiet_nan())
		{
			return x;
		}

		if (bits.is_inf())
		{
			fenv::set_errno_if_required(EDOM);
		}
		else if constexpr (deterministic_math)
		{
			return nan_from_inputs(x);
		}

		fenv::raise_except_if_required(CCM_FE_INVALID);
		return FPBits<T>::quiet_nan().get_val();
	}

	template <typename T>
	[[nodiscard]] constexpr T log_domain_error(T default_nan) noexcept
	{
		fenv::set_errno_if_required(EDOM);
		fenv::raise_except_if_required(CCM_FE_INVALID);
		return deterministic_math ? FPBits<T>::quiet_nan(types::Sign::NEG).get_val() : default_nan;
	}

	template <typename T>
	[[nodiscard]] constexpr T log_exceptional_result(T x) noexcept
	{
		const FPBits<T> bits(x);
		if (bits.is_zero())
		{
			fenv::set_errno_if_required(ERANGE);
			fenv::raise_except_if_required(CCM_FE_DIVBYZERO);
			return FPBits<T>::inf(types::Sign::NEG).get_val();
		}

		if (bits.is_nan())
		{
			if constexpr (deterministic_math)
			{
				return nan_from_inputs(x);
			}
			else if (bits.is_signaling_nan())
			{
				fenv::raise_except_if_required(CCM_FE_INVALID);
				return FPBits<T>::quiet_nan().get_val();
			}
			else
			{
				return x;
			}
		}

		if (bits.is_neg())
		{
			return log_domain_error(FPBits<T>::quiet_nan().get_val());
		}

		return x;
	}

	// For functions whose exact value is close to x but differs from it for every nonzero subnormal.
	template <typename T>
	[[nodiscard]] constexpr bool constant_inexact_subnormal(T x) noexcept
	{
		const FPBits<T> bits(x);
		if (bits.is_subnormal() && !bits.is_zero())
		{
			fenv::set_errno_if_required(ERANGE);
			return true;
		}

		return false;
	}

	template <typename T>
	[[nodiscard]] constexpr T overflow_result(types::Sign sign = types::Sign::POS) noexcept
	{
		fenv::set_errno_if_required(ERANGE);
		fenv::raise_except_if_required(CCM_FE_OVERFLOW | CCM_FE_INEXACT);
		int mode = fenv::get_rounding_mode();
		if (mode == CCM_FE_TOWARDZERO || mode == (sign.is_neg() ? CCM_FE_UPWARD : CCM_FE_DOWNWARD))
		{
			return FPBits<T>::max_normal(sign).get_val();
		}

		return FPBits<T>::inf(sign).get_val();
	}

	// The exact magnitude is at most half the least subnormal.
	template <typename T>
	[[nodiscard]] constexpr T underflow_result(types::Sign sign = types::Sign::POS) noexcept
	{
		fenv::set_errno_if_required(ERANGE);
		fenv::raise_except_if_required(CCM_FE_UNDERFLOW | CCM_FE_INEXACT);
		return fenv::get_rounding_mode() == (sign.is_neg() ? CCM_FE_DOWNWARD : CCM_FE_UPWARD) ? FPBits<T>::min_subnormal(sign).get_val()
																							  : FPBits<T>::zero(sign).get_val();
	}

	template <typename T>
	[[nodiscard]] constexpr T constant_overflow(types::Sign sign = types::Sign::POS) noexcept
	{
		return overflow_result<T>(sign);
	}

	template <typename T>
	[[nodiscard]] constexpr T constant_underflow(types::Sign sign = types::Sign::POS) noexcept
	{
		return underflow_result<T>(sign);
	}
} // namespace ccm::_internal::support::fp

/// \endcond

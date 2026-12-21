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

#include "../../config/compiler/apple_clang.hpp"
#include "../../predef/attributes/always_inline.hpp"
#include "../../predef/attributes/never_inline.hpp"
#include "../../types/sign.hpp"
#include "../bit_cast.hpp"
#include "../fenv/fenv_support.hpp"
#include "../fenv/host_fenv.hpp"
#include "../fenv/rounding_mode.hpp"
#include "../is_constant_evaluated.hpp"
#include "directional_rounding_utils.hpp"
#include "fp_bits.hpp"
#include "narrow_eval.hpp"

#include <cerrno>
#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::support::fp
{
	// Test several exponents with one unsigned comparison. Subtract the
	// lower endpoint in the raw encoding, then OR the offsets. The sign
	// bit can only affect itself. A negative offset wraps above the
	// power-of-two width, even when the original sign was set.
	template <unsigned Radius, typename T, typename... More>
	[[nodiscard]] CCM_ALWAYS_INLINE constexpr bool regular_exponents(T first, More... rest) noexcept
	{
		using Bits = FPBits<T>;
		using U	   = typename Bits::storage_type;
		static_assert(Radius > 0 && (Radius & (Radius - 1U)) == 0 && Radius < Bits::exponent_bias);
		static_assert((std::is_same_v<T, More> && ...));
		constexpr U first_exponent = U(Bits::exponent_bias - Radius);
		constexpr U low			   = first_exponent << Bits::significand_length;
		constexpr U width		   = U(2 * Radius) << Bits::significand_length;
		const U offsets			   = ((Bits(first).uintval() - low) | ... | (Bits(rest).uintval() - low));
		return (offsets & ~Bits::sign_mask) < width;
	}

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

	template <typename T>
	[[nodiscard]] constexpr bool needs_explicit_nan(T value) noexcept
	{
		// When reporting is disabled, quieting through arithmetic or a
		// hardware rounding instruction could still raise invalid.
		constexpr bool raises = (fenv::ccm_math_err_handling() & fenv::get_mode(fenv::ccm_math_err_mode::eErrnoExcept)) != 0;
		return (deterministic_math || !raises || is_constant_evaluated()) && FPBits<T>{value}.is_nan();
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

	// Reading a volatile scale keeps the inexact operation observable
	// even if a caller passes a constant and discards the result.
	template <class T>
	inline const volatile T correction_scale = sizeof(T) == 4 ? T{0x1p-26} : T{0x1p-55};

	template <class T>
	[[nodiscard]] CCM_NEVER_INLINE constexpr T round_small_by_bits(T x, types::Sign correction) noexcept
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
			// Rounding an outward correction of the largest finite
			// magnitude can cross the overflow boundary.
			if (bits.is_inf())
			{
				fenv::set_errno_if_required(ERANGE);
				fenv::raise_except_if_required(CCM_FE_OVERFLOW);
			}
		}

		// The largest subnormal can round up to the smallest normal and still signal underflow.
		if (subnormal || bits.get_biased_exponent() == 0)
		{
			fenv::set_errno_if_required(ERANGE);
			fenv::raise_except_if_required(CCM_FE_UNDERFLOW);
		}

		if (!is_constant_evaluated())
			fenv::raise_inexact_if_required();
		return bits.get_val();
	}

	template <typename T>
	[[nodiscard]] CCM_ALWAYS_INLINE constexpr T round_with_small_correction(T x, types::Sign correction) noexcept
	{
		const FPBits<T> bits(x);
#ifndef CCM_MATH_HAS_ASSUME_ROUND_NEAREST_ONLY
		constexpr bool raises = (fenv::ccm_math_err_handling() & fenv::get_mode(fenv::ccm_math_err_mode::eErrnoExcept)) != 0;
		if constexpr (raises && !has_excess_precision<T> && (get_fp_type<T>() == FPType::eBinary32 || get_fp_type<T>() == FPType::eBinary64))
		{
			// The caller has established the sign of a correction smaller
			// than either half spacing. Any nonzero amount inside the same
			// half spacing gives the same result in all four modes.
			// For precision p, |x| * 2^(-p-2) is at most a quarter of
			// the smaller spacing, including at a power of two. Require
			// this product to be normal. The upper bound covers |x|<4.
			constexpr unsigned least = FPBits<T>::fraction_length + 4;
			const unsigned e		 = bits.get_biased_exponent();
			if (!is_constant_evaluated() && e - least <= FPBits<T>::exponent_bias + 1U - least)
			{
				// Multiplication by a power of two is exact in this interval.
				// Keep x signed so callers that know the direction relative
				// to x need neither an absolute value nor a sign test.
				const T step						 = x * correction_scale<T>;
				const T result						 = bits.sign() == correction ? x + step : x - step;
				[[maybe_unused]] volatile T observed = result;
				return result;
			}
		}
#endif
		return round_small_by_bits(x, correction);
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
	[[nodiscard]] constexpr T domain_error(T default_nan, types::Sign deterministic_sign = types::Sign::NEG) noexcept
	{
		fenv::set_errno_if_required(EDOM);
		fenv::raise_except_if_required(CCM_FE_INVALID);
		return deterministic_math ? FPBits<T>::quiet_nan(deterministic_sign).get_val() : default_nan;
	}

	template <bool Binary = false, typename T>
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
			// Construct a quiet encoding before returning a floating value.
			// On i386, selecting the original input as a possible return
			// value can put a signaling NaN on the x87 stack too early.
			return nan_from_inputs(x);
		}

		if (bits.is_neg())
		{
#if defined(CCMATH_COMPILER_APPLE_CLANG)
			if constexpr (Binary)
				return domain_error(FPBits<T>::quiet_nan().get_val());
#endif
			return domain_error(FPBits<T>::quiet_nan(types::Sign::NEG).get_val());
		}

		return FPBits<T>::inf().get_val();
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

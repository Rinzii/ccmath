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

#include "../../config/arch/targets/x86.hpp"
#include "../../predef/inline_asm.hpp"
#include "../../predef/likely.hpp"		 // IWYU pragma: keep
#include "../../predef/optimization.hpp" // IWYU pragma: keep
#include "../../predef/unlikely.hpp"
#include "../fenv/fenv_support.hpp"
#include "../fenv/host_fenv.hpp"
#include "../fenv/rounding_mode.hpp"
#include "../is_constant_evaluated.hpp"
#include "fp_bits.hpp"

#include <cerrno>
#include <cstdint> // IWYU pragma: keep
#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::support::fp
{

	/// Exact zero with sign per the current rounding mode (downward yields −0).
	template <typename T>
	constexpr std::enable_if_t<std::is_floating_point_v<T>, T> signed_zero_for_current_mode() noexcept
	{
		if (fenv::get_rounding_mode() == CCM_FE_DOWNWARD)
		{
			return T(-0.0);
		}

		return T(0.0);
	}

	// NOLINTNEXTLINE
	enum class rounding_mode
	{
		eToNearest,
		eDownward,
		eUpward,
		eTowardZero,
		eToNearestFromZero,
	};

	template <typename T>
	[[nodiscard]] T rounding_barrier(T value) noexcept
	{
#ifdef CCM_ASM_FP_REGISTER
		if constexpr (sizeof(T) <= sizeof(double))
		{
			CCM_INLINE_ASM("" : "+" CCM_ASM_FP_REGISTER(value)); // NOLINT(*-no-assembler)
			return value;
		}
	#ifdef CCM_TARGET_ARCH_X86
		else if constexpr (get_fp_type<T>() == FPType::eBinary80)
		{
			CCM_INLINE_ASM("" : "+t"(value)); // NOLINT(*-no-assembler)
			return value;
		}
	#endif
#endif

		volatile T observed = value;
		return observed;
	}

	template <auto Round, typename... Args>
	[[nodiscard]] auto round_in_current_mode(Args... operands) noexcept
	{
#ifdef CCM_MATH_HAS_ASSUME_ROUND_NEAREST_ONLY
		return Round(operands...);
#else
		return rounding_barrier(Round(rounding_barrier(operands)...));
#endif
	}

	template <bool ShouldSignalExceptions, bool TininessBefore, typename T>
	[[nodiscard]] constexpr T round_significand(FPBits<T> truncated, bool round_bit, bool sticky_bit, bool unbounded_round_bit) noexcept
	{
		if (!round_bit && !sticky_bit)
		{
			return truncated.get_val();
		}

		int mode			 = fenv::get_rounding_mode();
		const bool increment = mode == CCM_FE_TONEAREST ? round_bit && (sticky_bit || (truncated.uintval() & 1U) != 0)
														: mode == (truncated.is_neg() ? CCM_FE_DOWNWARD : CCM_FE_UPWARD);
		const auto rounded	 = increment ? truncated.step_magnitude(true) : truncated;
		if constexpr (ShouldSignalExceptions)
		{
			int excepts = CCM_FE_INEXACT;
			if (CCM_UNLIKELY(rounded.is_inf()))
			{
				fenv::set_errno_if_required(ERANGE);
				excepts |= CCM_FE_OVERFLOW;
			}
			else if (CCM_UNLIKELY(!truncated.is_normal()))
			{
				const bool normal = rounded.is_normal();
				if (!normal)
				{
					fenv::set_errno_if_required(ERANGE);
				}

				if constexpr (TininessBefore)
				{
					excepts |= CCM_FE_UNDERFLOW;
				}
				else if (!normal || !round_bit || !(mode == CCM_FE_TONEAREST ? unbounded_round_bit : sticky_bit))
				{
					excepts |= CCM_FE_UNDERFLOW;
				}
			}

			fenv::raise_except_if_required(excepts);
		}

		return rounded.get_val();
	}

	template <typename T>
	// NOLINTNEXTLINE(readability-function-cognitive-complexity) - Has a natural complexity of around 60+. To avoid fracturing, we allow this.
	constexpr std::enable_if_t<std::is_floating_point_v<T>, T> directional_round(T val, rounding_mode provided_round_mode) noexcept
	{
		using FPBits_t	= _internal::support::fp::FPBits<T>;
		using Storage_t = typename FPBits_t::storage_type;

		FPBits_t const bits(val);

		if (bits.is_inf_or_nan() || bits.is_zero())
		{
			return !is_constant_evaluated() && bits.is_nan() ? rounding_barrier(val) + val : val;
		}

		bool const is_neg  = bits.is_neg();
		int const exponent = bits.get_exponent();

		// If our exponent is greater than the most negative possible mantissa, then x is in fact already an integral.
		if (exponent >= static_cast<int>(FPBits_t::fraction_length))
		{
			return val;
		}

		if (exponent <= -1)
		{
			switch (provided_round_mode)
			{
			case rounding_mode::eDownward  : return is_neg ? T(-1.0) : T(0.0);
			case rounding_mode::eUpward	   : return is_neg ? T(-0.0) : T(1.0);
			case rounding_mode::eTowardZero: return is_neg ? T(-0.0) : T(0.0);
			case rounding_mode::eToNearestFromZero:
				if (exponent < -1)
				{
					return T(is_neg ? -0.0 : 0.0); // abs(x) < 0.5
				}

				return T(is_neg ? -1.0 : 1.0); // abs(x) >= 0.5
			case rounding_mode::eToNearest: [[fallthrough]];
			default:
				if (exponent <= -2 || bits.get_mantissa() == 0)
				{
					// abs(x) <= 0.5
					return T(is_neg ? -0.0 : 0.0);
				}

				// abs(x) > 0.5
				return T(is_neg ? -1.0 : 1.0);
			}
		}

		auto trimming_length = static_cast<std::uint32_t>(FPBits_t::fraction_length - exponent);
		FPBits_t new_bits	 = bits;
		new_bits.set_mantissa((bits.get_mantissa() >> trimming_length) << trimming_length);
		T truncated_value = new_bits.get_val();

		// If the truncated value is the same as the original value, then the value is already integral.
		if (truncated_value == val)
		{
			return val;
		}

		// Bits below the rounding point and the half-way bit for tie handling.
		Storage_t const trimmed_value = bits.get_mantissa() & ((Storage_t(1) << trimming_length) - 1);
		Storage_t const half_value	  = Storage_t(1) << (trimming_length - 1);

		// If the event that the exponent is 0, the trimmed_length variable will be equal to the width of the mantissa and truncated_value_is_odd
		// will not be the correct value. In such instances, we handle this special case below inside the switch statement.
		Storage_t const truncated_value_is_odd = new_bits.get_mantissa() & (Storage_t(1) << trimming_length);

		switch (provided_round_mode)
		{
		case rounding_mode::eDownward  : return is_neg ? truncated_value - T(1.0) : truncated_value;
		case rounding_mode::eUpward	   : return is_neg ? truncated_value : truncated_value + T(1.0);
		case rounding_mode::eTowardZero: return truncated_value;
		case rounding_mode::eToNearestFromZero:
			if (trimmed_value >= half_value)
			{
				return is_neg ? truncated_value - T(1.0) : truncated_value + T(1.0);
			}

			return truncated_value;
		case rounding_mode::eToNearest: [[fallthrough]]; // The Default case is round to the nearest
		default:
			if (trimmed_value > half_value)
			{
				return is_neg ? truncated_value - T(1.0) : truncated_value + T(1.0);
			}
			else if (trimmed_value == half_value)
			{
				if (exponent == 0)
				{
					return is_neg ? T(-2.0) : T(2.0);
				}

				if (truncated_value_is_odd)
				{
					return is_neg ? truncated_value - T(1.0) : truncated_value + T(1.0);
				}

				return truncated_value;
			}
			else
			{
				return truncated_value;
			}
		}
	}

	template <typename T>
	constexpr std::enable_if_t<std::is_floating_point_v<T>, T> directional_round(T val, int host_mode) noexcept
	{
		using Bits = FPBits<T>;
		using UInt = typename Bits::storage_type;
		Bits bits{val};
		const int exponent = bits.get_exponent();
		if (exponent >= static_cast<int>(Bits::fraction_length) || bits.is_inf_or_nan())
		{
			return !is_constant_evaluated() && bits.is_nan() ? rounding_barrier(val) + val : val;
		}

		const bool nearest		  = host_mode == CCM_FE_TONEAREST;
		const bool away_from_zero = host_mode == (bits.is_neg() ? CCM_FE_DOWNWARD : CCM_FE_UPWARD);
		if (exponent < 0)
		{
			const bool one = CCM_LIKELY(nearest) ? exponent == -1 && bits.get_mantissa() != 0 : away_from_zero && !bits.is_zero();
			return (one ? Bits::one(bits.sign()) : Bits::zero(bits.sign())).get_val();
		}

		const int shift		 = static_cast<int>(Bits::fraction_length) - exponent;
		const UInt ones_bit	 = UInt{1} << shift;
		const UInt mask		 = ones_bit - 1;
		const UInt odd		 = (bits.get_explicit_mantissa() >> shift) & 1U;
		const UInt increment = CCM_LIKELY(nearest) ? (ones_bit >> 1) - 1 + odd : (away_from_zero ? mask : UInt{0});

		if constexpr (get_fp_type<T>() == FPType::eBinary80)
		{
			const UInt rounded = (bits.magnitude_rank() + increment) & ~mask;
			bits.set_biased_exponent(rounded >> Bits::fraction_length);
			bits.set_mantissa(rounded);
			return bits.get_val();
		}
		else
		{
			return Bits{(bits.uintval() + increment) & ~mask}.get_val();
		}
	}

	// Helper func to set results for exceptional cases.
	template <typename T>
	[[nodiscard]] constexpr T round_result_slightly_down(T value_rn)
	{
		if (is_constant_evaluated())
		{
			return value_rn;
		}

		return rounding_barrier(rounding_barrier(value_rn) - FPBits<T>::min_normal().get_val());
	}

	template <typename T>
	[[nodiscard]] constexpr T round_result_slightly_up(T value_rn)
	{
		if (is_constant_evaluated())
		{
			return value_rn;
		}

		return rounding_barrier(rounding_barrier(value_rn) + FPBits<T>::min_normal().get_val());
	}

} // namespace ccm::_internal::support::fp

/// \endcond

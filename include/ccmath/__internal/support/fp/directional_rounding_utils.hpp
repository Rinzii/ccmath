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

#include "ccmath/__internal/support/fenv/host_fenv.hpp"
#include "ccmath/__internal/support/fenv/rounding_mode.hpp"
#include "fp_bits.hpp"

#include <cstdint>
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
	// NOLINTNEXTLINE(readability-function-cognitive-complexity) - Has a natural complexity of around 60+. To avoid fracturing, we allow this.
	constexpr std::enable_if_t<std::is_floating_point_v<T>, T> directional_round(T val, rounding_mode provided_round_mode) noexcept
	{
		using FPBits_t	= _internal::support::fp::FPBits<T>;
		using Storage_t = typename FPBits_t::storage_type;

		FPBits_t const bits(val);

		if (bits.is_inf_or_nan() || bits.is_zero())
		{
			return val;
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
		switch (host_mode)
		{
		case CCM_FE_DOWNWARD  : return directional_round(val, rounding_mode::eDownward);
		case CCM_FE_UPWARD	  : return directional_round(val, rounding_mode::eUpward);
		case CCM_FE_TOWARDZERO: return directional_round(val, rounding_mode::eTowardZero);
		default				  : return directional_round(val, rounding_mode::eToNearest);
		}
	}

	// Helper func to set results for exceptional cases.
	template <typename T>
	constexpr T round_result_slightly_down(T value_rn)
	{
		volatile T tmp = value_rn;
		tmp -= FPBits<T>::min_normal().get_val();
		return tmp;
	}

	template <typename T>
	constexpr T round_result_slightly_up(T value_rn)
	{
		volatile T tmp = value_rn;
		tmp += FPBits<T>::min_normal().get_val();
		return tmp;
	}

} // namespace ccm::_internal::support::fp

/// \endcond

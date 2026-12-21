/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

/**
 * \file ccmath/ext/delta_angle.hpp
 * \ingroup ext
 * \brief Shortest signed angular distance in radians.
 */

#pragma once

#include "../__internal/support/fp/range_result.hpp"
#include "../math/basic/remainder.hpp"
#include "../math/numbers.hpp"
#include "repeat.hpp"

#include <type_traits>

namespace ccm::ext
{
	/**
	 * \addtogroup ext
	 * \{
	 */

	/**
	 * \brief Finds the shortest rotation from one angle to another.
	 * \tparam T Floating-point type of the arguments and result.
	 * \param current Starting angle in radians.
	 * \param target Target angle in radians.
	 * \return The signed rotation in radians, with a positive half turn for an exact tie.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T delta_angle(T current, T target) noexcept
	{
		constexpr T pi	   = numbers::pi_v<T>;
		constexpr T period = T(2) * pi;
		const T difference = target - current;
		using Bits		   = _internal::support::fp::FPBits<T>;
		// Adding a full turn first can round away a small negative difference.
		if (Bits(difference).abs().uintval() <= Bits(period).uintval())
		{
			if constexpr (sizeof(T) <= 8)
			{
				using UInt			 = typename Bits::storage_type;
				const UInt bits		 = Bits(difference).uintval();
				const UInt magnitude = bits & ~Bits::sign_mask;
				// Only the negative half turn wraps to +pi.
				const UInt wrap = UInt(0) - static_cast<UInt>(magnitude + (bits >> (Bits::storage_length - 1)) > Bits(pi).uintval());
				return difference - Bits((bits & Bits::sign_mask) | (wrap & Bits(period).uintval())).get_val();
			}
			else
			{
				// Compare the encoded constant because x87 FLDPI uses the current rounding mode.
				constexpr auto half = Bits(pi).uintval();
				const auto mag		= Bits(difference).abs().uintval();
				const bool turn		= mag > half || (mag == half && Bits(difference).is_neg());
				const T shift		= turn ? (Bits(difference).is_neg() ? -period : period) : Bits::zero(Bits(difference).sign()).get_val();
				return difference - shift;
			}
		}
		if (!Bits(difference).is_finite())
		{
			return _internal::support::fp::deterministic_result(ext::repeat(difference, period), current, target);
		}
		const T delta = ccm::remainder(difference, period);
		if (delta == T(0))
			return delta - delta;
		if constexpr (sizeof(T) > 8)
		{
			constexpr auto tie = Bits(-pi).uintval();
			return Bits(delta).uintval() == tie ? -delta : delta;
		}
		else
			return delta == -pi ? pi : delta;
	}

	/**
	 * \}
	 */

} // namespace ccm::ext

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
#include "../../../__internal/support/fp/fp_bits.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::gen
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T trunc_gen(T num) noexcept
	{
		using FPBits_t	= support::fp::FPBits<T>;
		using Storage_t = typename FPBits_t::storage_type;

		FPBits_t bits(num);

		// If x == ±∞ then return num
		// If x == ±NaN then return num
		if (CCM_UNLIKELY(bits.is_inf_or_nan()))
		{
			return num;
		}

		// If x == ±0 then return num
		if (CCM_UNLIKELY(num == 0.0))
		{
			return num;
		}

		const int exponent = bits.get_exponent();

		// If the exponent is greater than or equal to the fraction length, then we will return the number as is since it is already an integer.
		if (exponent >= FPBits_t::fraction_length)
		{
			return num;
		}

		// If our exponent is set up such that the abs(x) is less than 1 we will instead return 0.
		if (exponent <= -1)
		{
			return FPBits_t::zero(bits.sign()).get_val();
		}

		// Perform the truncation
		const int trimming_size		  = FPBits_t::fraction_length - exponent;
		const auto truncated_mantissa = static_cast<Storage_t>((bits.get_mantissa() >> trimming_size) << trimming_size);
		bits.set_mantissa(truncated_mantissa);
		return bits.get_val();
	}

} // namespace ccm::_internal::gen

/// \endcond

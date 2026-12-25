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

#include "../../../__internal/support/bit_cast.hpp"
#include "../../../__internal/support/fp/fp_bits.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::gen
{

	template <typename T, std::enable_if_t<std::is_same_v<T, float> || std::is_same_v<T, double>, bool> = true>
	[[nodiscard]] constexpr bool issubnormal_gen(const T & num) noexcept
	{
		// Read the bits of the caller's object. The FPBits(T) constructor takes a copy, which can change
		// the bits on some targets, so build FPBits from the storage integer instead.
		using FPBits_t = support::fp::FPBits<T>;
		const FPBits_t bits(support::bit_cast<typename FPBits_t::storage_type>(num));

		// A subnormal has a zero exponent and a nonzero fraction. is_subnormal() only tests the exponent, so it
		// also accepts both zeros. Exclude them through the fraction rather than with !is_zero(): optimizing
		// Clang turns is_zero() on a value in a register into a floating-point comparison with zero, which raises
		// FE_INVALID for a signaling NaN and, on x86, the denormal operand flag for a subnormal.
		return bits.is_subnormal() && bits.get_mantissa() != 0;
	}

} // namespace ccm::_internal::gen

/// \endcond

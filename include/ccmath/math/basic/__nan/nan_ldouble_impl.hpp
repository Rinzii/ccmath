#include "ccmath/__internal/support/bits.hpp"
#include "ccmath/__internal/support/helpers/digit_to_int.hpp"
#include "ccmath/__internal/types/int128_types.hpp"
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

#include <cstdint>
#include <limits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::impl
{

	constexpr long double nan_ldouble_impl(const char * arg) noexcept;

#ifndef CCM_TYPES_LONG_DOUBLE_IS_FLOAT64
	constexpr long double nan_ldouble_impl(const char * arg) noexcept
	{

		if constexpr (!std::numeric_limits<long double>::is_iec559)
		{
			return 0.0;
		}

	#if defined(_MSC_VER) && !defined(__clang__)
		// Currently, MSVC always returns a Quiet NaN no matter if a payload is
		// provided or not. This is different from GCC and Clang which do allow payloads to be set.
		// So if we detect we are using MSVC without Clang-CL then
		// we can just return NaN and not bother doing any extra work.
		// To properly mimic the behavior of MSVC.
		return std::numeric_limits<long double>::quiet_NaN(); // Default NaN
	#endif

		if (arg == nullptr)
		{
			return std::numeric_limits<long double>::quiet_NaN(); // Default NaN
		}

		// NOLINTBEGIN
		if (arg[0] == '\0') //
		{
			return std::numeric_limits<long double>::quiet_NaN(); // Default NaN
		}

		bool has_hex_been_detected{false};

		// Check for a hex prefix and if its detected, skip the prefix and set the flag.
		if (arg[0] == '0' && (arg[1] == 'x' || arg[1] == 'X'))
		{
			arg += 2;
			has_hex_been_detected = true;
		}

		if (!has_hex_been_detected)
		{
			// Check that all of are the characters are numbers. If we detect a non-number, return the default NaN.
			for (std::size_t i = 0; arg[i] != '\0'; ++i) // NOLINT
			{
				if (arg[i] < '0' || arg[i] > '9')
				{
					return std::numeric_limits<long double>::quiet_NaN(); // Default NaN
				}
			}
		}

		std::uint64_t dbl_bits{0};

		if (has_hex_been_detected)
		{
			for (std::size_t i = 0; arg[i] != '\0'; ++i)
			{
				dbl_bits *= 16;
				dbl_bits += static_cast<std::uint8_t>(support::helpers::digit_to_int(arg[i]));
				if (i >= 15)
				{
					dbl_bits %= 1'000'000'000'000'000'000ULL;
				}
			}
		}
		else
		{
			for (std::size_t i = 0; arg[i] != '\0'; ++i)
			{
				dbl_bits *= 10;
				dbl_bits += static_cast<std::uint8_t>(arg[i] - '0');
				if (i >= 15)
				{
					dbl_bits %= 1'000'000'000'000'000'000ULL;
				}
			}
		}

		// NOLINTEND

		const auto quiet_nan_bits = support::bit_cast<types::uint128_t>(std::numeric_limits<long double>::quiet_NaN());
		return support::bit_cast<long double>(quiet_nan_bits | dbl_bits);
	}
#endif

} // namespace ccm::_internal::impl

/// \endcond

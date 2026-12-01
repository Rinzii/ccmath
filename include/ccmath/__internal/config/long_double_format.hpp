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
namespace ccm::_internal::config
{

	enum class LongDoubleFormat : std::uint8_t
	{
		eDouble,
		eX87Extended,
		eIEEEBinary128,
		eUnknown,
	};

	constexpr LongDoubleFormat detect_long_double_format() noexcept
	{
		constexpr int digits	   = std::numeric_limits<long double>::digits;
		constexpr int max_exponent = std::numeric_limits<long double>::max_exponent;

		if constexpr (digits == 53 && max_exponent == 1024)
		{
			return LongDoubleFormat::eDouble;
		}
		else if constexpr (digits == 64 && max_exponent == 16384)
		{
			return LongDoubleFormat::eX87Extended;
		}
		else if constexpr (digits == 113 && max_exponent == 16384)
		{
			return LongDoubleFormat::eIEEEBinary128;
		}
		else
		{
			return LongDoubleFormat::eUnknown;
		}
	}

	constexpr const char * long_double_format_name(LongDoubleFormat format) noexcept
	{
		switch (format)
		{
		case LongDoubleFormat::eDouble		 : return "double_shaped";
		case LongDoubleFormat::eX87Extended	 : return "x87_float80";
		case LongDoubleFormat::eIEEEBinary128: return "ieee_binary128";
		case LongDoubleFormat::eUnknown		 : return "unknown";
		}

		return "unknown";
	}

} // namespace ccm::_internal::config

/// \endcond

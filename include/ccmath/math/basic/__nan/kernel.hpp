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

#include "../../../__internal/support/fp/fp_bits.hpp"
#include "../../../__internal/support/helpers/digit_to_int.hpp"
#include "../../../__internal/support/is_constant_evaluated.hpp"
#include "../../../__internal/types/sign.hpp"
#include "builtin.hpp"

#include <limits>
#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::gen
{

	template <typename T>
	constexpr T default_nan() noexcept
	{
#ifdef CCM_CONFIG_DETERMINISTIC
		return support::fp::FPBits<T>::quiet_nan().get_val();
#else
		if (support::is_constant_evaluated())
		{
			if constexpr (builtin::has_constexpr_nan<T>)
			{
				return builtin::nan_ct<T>();
			}
			else
			{
				return std::numeric_limits<T>::quiet_NaN();
			}
		}
		else if constexpr (builtin::has_runtime_nan<T>)
		{
			return builtin::nan_rt<T>();
		}
		else
		{
			return std::numeric_limits<T>::quiet_NaN();
		}
#endif
	}

	template <typename T>
	constexpr T nan_gen([[maybe_unused]] const char * arg) noexcept
	{
		if constexpr (!std::numeric_limits<T>::is_iec559)
		{
			return T{};
		}

#if defined(_MSC_VER) && !defined(__clang__) && !defined(CCM_CONFIG_DETERMINISTIC)
		return default_nan<T>();
#else
	#if defined(_MSC_VER) && !defined(CCM_CONFIG_DETERMINISTIC)
		if constexpr (std::is_same_v<T, double>)
		{
			return default_nan<T>();
		}
	#endif

		if (arg == nullptr || *arg == '\0')
		{
			return default_nan<T>();
		}

		const bool hex = arg[0] == '0' && (arg[1] == 'x' || arg[1] == 'X');
		if (hex)
		{
			arg += 2;
		}

		using Bits		= support::fp::FPBits<T>;
		using Storage	= typename Bits::storage_type;
		const auto base = static_cast<Storage>(hex ? 16 : 10);
		Storage payload{};
		for (; *arg != '\0'; ++arg)
		{
			const int digit = support::helpers::digit_to_int(*arg);
			if (digit < 0 || (!hex && digit >= 10))
			{
				return default_nan<T>();
			}

			payload = (payload * base + static_cast<Storage>(digit)) & Bits::fraction_mask;
		}

		return Bits::quiet_nan(types::Sign::POS, payload).get_val();
#endif
	}

} // namespace ccm::_internal::gen

/// \endcond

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

#include "fp/range_result.hpp"

#include <type_traits>

namespace ccm::_internal::support
{
	template <typename Result, typename... Args>
	using enable_if_arithmetic_t = std::enable_if_t<(std::is_arithmetic_v<Args> && ...), Result>;

	template <typename T>
	using cmath_promote_t = std::conditional_t<std::is_integral_v<T>, double, std::remove_cv_t<T>>;

	template <typename... Args>
	using cmath_result_t = enable_if_arithmetic_t<std::common_type_t<cmath_promote_t<Args>...>, Args...>;

	template <typename To, typename From>
	[[nodiscard]] constexpr To cmath_promote(From & value) noexcept(noexcept(static_cast<To>(value)))
	{
		using Source = std::remove_cv_t<From>;
		if constexpr (fp::deterministic_math && std::is_floating_point_v<Source> && std::is_floating_point_v<To> && !std::is_same_v<Source, To>)
		{
			using In  = fp::FPBits<Source>;
			using Out = fp::FPBits<To>;
			static_assert(Out::fraction_length >= In::fraction_length);
			const In bits(value);
			if (bits.is_nan())
			{
				if (bits.is_signaling_nan())
				{
					fenv::raise_except_if_required(CCM_FE_INVALID);
				}

				const auto fraction = static_cast<typename Out::storage_type>(bits.get_mantissa()) << (Out::fraction_length - In::fraction_length);
				return Out::quiet_nan(bits.sign(), fraction).get_val();
			}
		}

		return static_cast<To>(value);
	}
} // namespace ccm::_internal::support

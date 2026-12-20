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
#include "../../../__internal/support/fenv/fenv_support.hpp"
#include "../../../__internal/support/fenv/rounding_mode.hpp"
#include "../../../__internal/support/fp/fp_bits.hpp"
#include "builtin.hpp"
#include "kernel.hpp"

#include <limits>
#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T>
	[[nodiscard]] constexpr bool pow_needs_near_one_kernel([[maybe_unused]] T base, [[maybe_unused]] T exp) noexcept
	{
#ifdef _WIN32
		if constexpr (std::numeric_limits<T>::digits == std::numeric_limits<double>::digits)
		{
			return gen::impl::internal::impl::is_pow_near_one(static_cast<double>(base), static_cast<double>(exp));
		}
#endif
		return false;
	}

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	T pow_rt(T base, T exp)
	{
#ifndef CCM_CONFIG_ENFORCE_COMPILE_TIME_MATH
		if constexpr (builtin::has_runtime_pow<T> && (!std::is_same_v<T, double> || support::fenv::is_errno_enabled()))
		{
			if (CCM_UNLIKELY(!support::fenv::rounding_mode_is_round_to_nearest() || pow_needs_near_one_kernel(base, exp)))
			{
				return gen::pow_gen<T>(base, exp);
			}

	#ifdef CCM_TYPES_LONG_DOUBLE_IS_FLOAT80
			if constexpr (std::is_same_v<T, long double>)
			{
				const support::fp::FPBits<T> bits(base);
				if (CCM_UNLIKELY(bits.is_inf() || bits.is_zero()))
				{
					return gen::pow_gen(base, exp);
				}
			}
	#endif

			return builtin::pow_rt(base, exp);
		}
#endif

		return gen::pow_gen<T>(base, exp);
	}

} // namespace ccm::_internal::rt

/// \endcond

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

#include "../../../__internal/math/misc/gamma_double_impl.hpp"
#include "../../../__internal/math/policy/type_split.hpp"
#include "../../../__internal/support/fenv/rounding_mode.hpp"
#include "../../../__internal/support/fp/fp_bits.hpp"
#include "builtin.hpp"
#include "lgamma_impl.hpp"
#include "system.hpp" // IWYU pragma: keep

#include <limits>
#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	[[nodiscard]] T lgamma_rt(T num) noexcept
	{
		const support::fp::FPBits<T> bits(num);
		if (bits.is_zero())
		{
			return static_cast<T>(_internal::lgamma_double(0.0));
		}

		if constexpr (std::numeric_limits<T>::digits == std::numeric_limits<double>::digits)
		{
			if (bits.is_neg() || (bits.is_finite() && num >= impl::lgamma_detail::k_scaled_stirling_threshold))
			{
				return static_cast<T>(_internal::lgamma_double(static_cast<double>(num)));
			}
		}

		if constexpr (std::is_same_v<T, float>)
		{
			if (bits.is_neg())
			{
				const auto argument = static_cast<std::common_type_t<T, double>>(num);
				if (impl::detail::is_integer(argument) || !support::fenv::rounding_mode_is_round_to_nearest())
				{
					return _internal::lgamma_float(num);
				}

				if (argument > impl::lgamma_detail::k_reflection_threshold)
				{
					return impl::lgamma_detail::log_gamma_shifted_float(argument);
				}

#ifdef CCM_CONFIG_SYSTEM_MATH
				return static_cast<float>(detail::sys::lgamma_call(argument));
#else
				if constexpr (builtin::has_runtime_lgamma<T>)
				{
					return static_cast<float>(builtin::lgamma_rt(argument));
				}
#endif
			}
		}

#ifdef CCM_CONFIG_SYSTEM_MATH
		return detail::sys::lgamma_call(num);
#else
		if constexpr (builtin::has_runtime_lgamma<T>)
		{
			return builtin::lgamma_rt(num);
		}
		else if constexpr (std::numeric_limits<T>::digits > std::numeric_limits<double>::digits)
		{
			return _internal::lgamma_wide(num);
		}
		else
		{
			return detail::dispatch_float_double(num, _internal::lgamma_float, _internal::lgamma_double);
		}
#endif
	}

} // namespace ccm::_internal::rt

/// \endcond

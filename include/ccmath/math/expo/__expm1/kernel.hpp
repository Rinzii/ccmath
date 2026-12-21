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

#include "../../../__internal/math/expo/exp_double_impl.hpp"
#include "../../../__internal/math/expo/exp_float_impl.hpp"
#include "../../../__internal/math/expo/extended.hpp"
#include "../../../__internal/support/is_constant_evaluated.hpp"

#include <limits>
#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::gen
{

	// The hyperbolic functions still need full precision internally when deterministic expm1 returns a binary64 result.
	template <typename T, bool Intermediate = false>
	constexpr T expm1_gen(T num) noexcept
	{
		if constexpr (std::is_same_v<T, float>)
		{
			return _internal::impl::expm1_float_impl(num);
		}
		else if constexpr (std::is_same_v<T, double>)
		{
			return _internal::impl::expm1_double_impl(num);
		}
		else if constexpr (std::numeric_limits<T>::digits > std::numeric_limits<double>::digits)
		{
#if defined(CCM_CONFIG_DETERMINISTIC)
			// The result just above -1 depends on the destination precision under upward and toward-zero rounding.
			if (!Intermediate && !support::is_constant_evaluated())
			{
				// Check for overflow before narrowing so we still report ERANGE.
				if (support::fp::FPBits<T>(num).is_finite())
				{
					if (num >= T(1024))
						return static_cast<T>(support::fp::overflow_result<double>());
					if (num <= -T(1024))
						return static_cast<T>(_internal::impl::expm1_large_negative<double>());
				}
				return static_cast<T>(_internal::impl::expm1_double_impl(static_cast<double>(num)));
			}
#endif
			return _internal::impl::extended::exponential<_internal::impl::extended::Exponential::minus_one>(num);
		}
		else
		{
			return static_cast<T>(_internal::impl::expm1_double_impl(static_cast<double>(num)));
		}
	}

} // namespace ccm::_internal::gen

/// \endcond

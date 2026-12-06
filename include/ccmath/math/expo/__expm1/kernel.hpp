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

#include "ccmath/math/expo/__exp/kernel.hpp"
#include "ccmath/math/expo/__expm1/expm1_impl.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::gen
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T expm1_gen(T num) noexcept
	{
		if constexpr (std::is_same_v<T, float>)
		{
			return _internal::expm1_float(num);
		}
		else if constexpr (std::is_same_v<T, double>)
		{
			return _internal::expm1_double(num);
		}
		else
		{
			if constexpr (std::numeric_limits<T>::max_exponent > std::numeric_limits<double>::max_exponent)
			{
				if (support::is_constant_evaluated() && support::fp::FPBits<T>(num).is_finite())
				{
					if (num > T(700))
					{
						return exp_wide_range(num);
					}

					if (num < T(-64))
					{
						if (num >= -T(std::numeric_limits<T>::digits))
						{
							return exp_wide_range(num) - T(1);
						}

						const int mode = support::fenv::constant_eval_rounding_mode();
						return mode == CCM_FE_UPWARD || mode == CCM_FE_TOWARDZERO ? -T(1) + std::numeric_limits<T>::epsilon() / T(2) : -T(1);
					}

					if (support::fp::FPBits<T>(num).abs().get_val() <= std::numeric_limits<double>::min())
					{
						(void)support::fp::constant_inexact_subnormal(num);
						return num;
					}
				}
			}

			return static_cast<T>(_internal::expm1_double(static_cast<double>(num)));
		}
	}

} // namespace ccm::_internal::gen

/// \endcond

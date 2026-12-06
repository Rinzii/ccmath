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

#include "ccmath/__internal/math/expo/exp2_float_impl.hpp"
#include "ccmath/__internal/support/helpers/internal_ldexp.hpp"
#include "ccmath/math/expo/__exp2/exp2_double_impl.hpp"

#include <limits>
#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::gen
{

	// TODO(IanP): Wire internal poly_approx_* kernels here instead of delegating to exp2_*_impl.
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T exp2_gen(T num) noexcept // NOLINT(bugprone-exception-escape)
	{
		if constexpr (std::is_same_v<T, float>)
		{
			return _internal::exp2_float(num);
		}
		else if constexpr (std::is_same_v<T, double>)
		{
			return _internal::exp2_double(num);
		}
		else
		{
			if constexpr (std::numeric_limits<T>::max_exponent > std::numeric_limits<double>::max_exponent)
			{
				if (support::is_constant_evaluated() && (num >= T(1024) || num < T(-1022)) && support::fp::FPBits<T>(num).is_finite())
				{
					constexpr int min_power = std::numeric_limits<T>::min_exponent - std::numeric_limits<T>::digits;
					if (num >= std::numeric_limits<T>::max_exponent)
					{
						return support::fp::constant_overflow<T>();
					}

					if (num <= min_power - 1)
					{
						return support::fp::constant_underflow<T>();
					}

					// Keep the power of two in the destination format, not in the binary64 approximation kernel.
					const auto exponent = static_cast<int>(num);
					const T fraction	= num - static_cast<T>(exponent);
					const T factor		= fraction == T(0) ? T(1) : static_cast<T>(_internal::exp2_double(static_cast<double>(fraction)));
					const T result		= support::helpers::constexpr_ldexp(factor, exponent);
					if (fraction != T(0) && support::fp::FPBits<T>(result).is_subnormal())
					{
						support::fenv::set_errno_if_required(ERANGE);
					}

					return result;
				}
			}

			return static_cast<T>(_internal::exp2_double(static_cast<double>(num)));
		}
	}

} // namespace ccm::_internal::gen

/// \endcond

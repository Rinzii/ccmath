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

#include "ccmath/__internal/support/fenv/rounding_mode.hpp"
#include "ccmath/__internal/support/fp/fma.hpp"
#include "ccmath/__internal/support/fp/fp_bits.hpp"
#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/__internal/types/double_double.hpp"
#include "ccmath/math/basic/__fma/builtin.hpp"

#include <limits>
#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::support
{

	// Simple wrapper for fma

	template <typename T, bool HasConstexprBuiltinFma = builtin::has_constexpr_fma<T>>
	struct multiply_add_builtin
	{
		static constexpr T call(T x, T y, T z)
		{
			if (is_constant_evaluated())
			{
				if constexpr (std::is_same_v<T, double>)
				{
					return types::exact_fma(x, y, z);
				}
				else if constexpr (std::is_same_v<T, float> && fenv::configured_rounding_mode == CCM_FE_TONEAREST)
				{
					using Bits = fp::FPBits<float>;
					if (Bits(x).is_finite() && Bits(y).is_finite() && Bits(z).is_finite())
					{
						// The binary32 product is exact in binary64. Round the sum to odd to preserve midpoint direction.
						const double product = static_cast<double>(x) * static_cast<double>(y);
						const double odd	 = types::add_round_to_odd(product, static_cast<double>(z));
						const double mag	 = fp::FPBits<double>::abs_value(odd);
						if (mag >= std::numeric_limits<float>::min() && mag <= std::numeric_limits<float>::max())
						{
							return static_cast<float>(odd);
						}
					}
				}
			}
			else if constexpr (builtin::has_runtime_fma<T>)
			{
				return builtin::fma_rt(x, y, z);
			}

			return fp::generic_fma(x, y, z);
		}
	};

	template <typename T>
	struct multiply_add_builtin<T, true>
	{
		static constexpr T call(T x, T y, T z)
		{
			return builtin::fma_ct(x, y, z);
		}
	};

	template <typename T>
	constexpr std::enable_if_t<(sizeof(T) > sizeof(void *)), T> multiply_add(const T & x, const T & y, const T & z)
	{
		return (x * y) + z;
	}

	template <typename T>
	constexpr std::enable_if_t<(sizeof(T) <= sizeof(void *)), T> multiply_add(T x, T y, T z)
	{
		return (x * y) + z; // We can only hope the compiler optimizes this.
	}

#ifdef CCMATH_TARGET_CPU_HAS_FMA

	constexpr float multiply_add(float x, float y, float z)
	{
		return multiply_add_builtin<float>::call(x, y, z);
	}

	constexpr double multiply_add(double x, double y, double z)
	{
		return multiply_add_builtin<double>::call(x, y, z);
	}
#endif

	// Specialization for DoubleDouble FMA.
	// Assuming |c| >= |a * b|.
	template <>
	constexpr types::DoubleDouble multiply_add<types::DoubleDouble>(const types::DoubleDouble & x, const types::DoubleDouble & y, const types::DoubleDouble & z)
	{
		return add(z, quick_mult(x, y));
	}

} // namespace ccm::_internal::support

/// \endcond

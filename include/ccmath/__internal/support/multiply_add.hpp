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

#include "../config/abi.hpp"
#include "../cpp/limits.hpp"
#include "../cpp/type_traits.hpp"
#include "../math/accel/scalar.hpp"
#include "../predef/attributes/always_inline.hpp"
#include "../types/double_double.hpp"
#include "fenv/rounding_mode.hpp"
#include "fp/fma.hpp"
#include "fp/fp_bits.hpp"
#include "is_constant_evaluated.hpp"
#include "math_support.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace support
	{
		template <typename T>
		constexpr T fused_multiply_add(T x, T y, T z)
		{
			if (is_constant_evaluated())
			{
				if constexpr (cpp::is_same_v<T, double>)
				{
					return types::exact_fma(x, y, z);
				}
				else
				{
					if constexpr (cpp::is_same_v<T, float> && fenv::configured_rounding_mode == CCM_FE_TONEAREST)
					{
						using Bits = fp::FPBits<float>;
						if (Bits(x).is_finite() && Bits(y).is_finite() && Bits(z).is_finite())
						{
							// The binary32 product is exact in binary64. Round the sum to odd to preserve midpoint direction.
							const double product = static_cast<double>(x) * static_cast<double>(y);
							const double odd	 = types::add_round_to_odd(product, static_cast<double>(z));
							const double mag	 = fp::FPBits<double>::abs_value(odd);
							if (mag >= cpp::numeric_limits<float>::min() && mag <= cpp::numeric_limits<float>::max())
							{
								return static_cast<float>(odd);
							}
						}
					}

					return fp::generic_fma(x, y, z);
				}
			}

			if constexpr (rt::has_native_fma<T>)
			{
				if (rt::use_native_math())
				{
					return rt::ScalarMath<T>::fmadd(x, y, z);
				}
			}

			return fp::generic_fma(x, y, z);
		}

		// The split product assumes near cancellation. See tools/proofs/math/power/small_powers.py for the error bound.
		template <typename T>
		CCM_ALWAYS_INLINE constexpr T product_residual(T a, T b, T offset) noexcept
		{
			if constexpr (cpp::is_same_v<T, double> && rt::use_fused_multiply_add)
			{
				return support::fused_multiply_add(a, b, offset);
			}
			else
			{
				using Bits			= support::fp::FPBits<T>;
				constexpr auto mask = support::mask_trailing_zeros<typename Bits::storage_type, (cpp::numeric_limits<T>::digits + 1) / 2>();
#if defined(CCMATH_HAS_SCALAR_SSE2) && defined(CCMATH_COMPILER_MSVC)
				if constexpr (cpp::is_same_v<T, double>)
				{
					if (!support::is_constant_evaluated())
					{
						const auto keep = _mm_castsi128_pd(_mm_set_epi64x(0, -(1LL << 27)));
						const double x	= _mm_cvtsd_f64(_mm_and_pd(_mm_set_sd(a), keep));
						const double y	= _mm_cvtsd_f64(_mm_and_pd(_mm_set_sd(b), keep));
						return (x * y + offset) + (x * (b - y) + (a - x) * b);
					}
				}
#endif
				const T a_hi = Bits(Bits(a).uintval() & mask).get_val();
				const T b_hi = Bits(Bits(b).uintval() & mask).get_val();
				return (a_hi * b_hi + offset) + (a_hi * (b - b_hi) + (a - a_hi) * b);
			}
		}

		template <typename T>
		constexpr cpp::enable_if_t<(sizeof(T) > sizeof(void *)), T> multiply_add(const T & x, const T & y, const T & z)
		{
			return (x * y) + z;
		}

		template <typename T>
		constexpr cpp::enable_if_t<(sizeof(T) <= sizeof(void *)), T> multiply_add(T x, T y, T z)
		{
			return (x * y) + z; // We can only hope the compiler optimizes this.
		}

#ifdef CCMATH_USE_FUSED_MULTIPLY_ADD

		constexpr float multiply_add(float x, float y, float z)
		{
			return fused_multiply_add(x, y, z);
		}

		constexpr double multiply_add(double x, double y, double z)
		{
			return fused_multiply_add(x, y, z);
		}
#endif

		// Specialization for DoubleDouble FMA.
		// Assuming |c| >= |a * b|.
		template <>
		constexpr types::DoubleDouble multiply_add<types::DoubleDouble>(const types::DoubleDouble & x, const types::DoubleDouble & y,
																		const types::DoubleDouble & z)
		{
			return add(z, quick_mult(x, y));
		}
	} // namespace support

CCM_END_INTERNAL_NAMESPACE

/// \endcond

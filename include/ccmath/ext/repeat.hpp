/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

/**
 * \file ccmath/ext/repeat.hpp
 * \ingroup ext
 * \brief Periodic wrapping with a floor-based remainder.
 */

#pragma once

#include "../__internal/config/abi.hpp"
#include "../__internal/cpp/limits.hpp"
#include "../__internal/cpp/type_traits.hpp"
#include "../__internal/predef/attributes/always_inline.hpp"
#include "../__internal/support/fp/range_result.hpp"
#include "../math/basic/fmod.hpp"
#include "../math/nearest/floor.hpp"

CCM_BEGIN_NAMESPACE

	namespace ext
	{
		/**
		 * \addtogroup ext
		 * \{
		 */

		namespace unsafe
		{
			/**
			 * \ingroup ext_unsafe
			 * \brief Wraps a value without checking for a zero period.
			 * \tparam T Floating-point type of the arguments and result.
			 * \param value Value to wrap.
			 * \param length Period of the interval.
			 * \return The remainder after rounding the quotient down.
			 */
			template <typename T, _internal::cpp::enable_if_floating_point_t<T> = true>
			CCM_ALWAYS_INLINE constexpr T repeat(T value, T length) noexcept
			{
				using Bits = _internal::support::fp::FPBits<T>;
				if constexpr (sizeof(T) <= 8 && (sizeof(T) <= 4 || sizeof(void *) >= 8))
				{
					using UInt				= typename Bits::storage_type;
					using Wide				= UInt;
					constexpr int f			= Bits::fraction_length;
					constexpr UInt one		= UInt(1) << f;
					constexpr UInt limit	= Bits::exponent_mask;
					constexpr UInt smallest = (f + 1) * one;
					const UInt a			= Bits(value).abs().uintval();
					const UInt b			= Bits(length).abs().uintval();
					const UInt ex			= a >> f;
					const UInt ey			= b >> f;
					const UInt e			= ex < ey ? ex : ey;
					if (a - smallest < limit - smallest && b - smallest < limit - smallest && ex - e <= _internal::cpp::numeric_limits<Wide>::digits - f - 1)
					{
						const Wide numerator = static_cast<Wide>((a & Bits::fraction_mask) | one) << (ex - e);

						// When ex < ey we can keep x unchanged by making the divisor larger than any numerator.
						const Wide divisor = (b & Bits::fraction_mask) | one | (static_cast<UInt>(ex < ey) << (f + 1));
						const UInt mag	   = static_cast<UInt>(numerator % divisor);
						if (mag == 0)
						{
							return value - value;
						}

						const UInt scale  = ((e - f) << f) | (Bits(value).uintval() & Bits::sign_mask);
						const T r		  = static_cast<T>(static_cast<_internal::cpp::make_signed_t<UInt>>(mag)) * Bits(scale).get_val();
						const UInt adjust = UInt(0) - ((Bits(value).uintval() ^ Bits(length).uintval()) >> (Bits::storage_length - 1));
						return r + Bits(Bits(length).uintval() & adjust).get_val();
					}
				}

				if (!Bits(value).is_finite() || !Bits(length).is_finite() || Bits(length).is_zero())
				{
					return _internal::support::fp::deterministic_result(value - (ccm::floor(value / length) * length), value, length);
				}

				// Direct division can overflow or lose the fractional part. The truncating remainder needs at most one adjustment.
				const T r = ccm::fmod(value, length);

#if defined(CCMATH_HAS_SCALAR_SSE2) && (defined(_M_IX86) || defined(__i386__))
				if constexpr (sizeof(T) == 8)
				{
					if (!_internal::support::is_constant_evaluated())
					{
						const auto a = _mm_set_sd(static_cast<double>(r)), b = _mm_set_sd(static_cast<double>(length));
						if (_mm_comieq_sd(a, _mm_setzero_pd()))
						{
							return r - r;
						}

						const auto mask = _mm_castsi128_pd(_mm_set1_epi32(-_mm_movemask_pd(_mm_xor_pd(a, b))));
						return _mm_cvtsd_f64(_mm_add_sd(a, _mm_and_pd(mask, b)));
					}
				}
#endif
				if (r == T(0))
				{
					return r - r;
				}

				if constexpr (sizeof(T) <= 8)
				{
					using UInt		  = typename Bits::storage_type;
					const UInt adjust = UInt(0) - ((Bits(value).uintval() ^ Bits(length).uintval()) >> (Bits::storage_length - 1));
					return r + Bits(Bits(length).uintval() & adjust).get_val();
				}
				else
				{
					return Bits(r).sign() == Bits(length).sign() ? r : r + length;
				}
			}
		} // namespace unsafe

		/**
		 * \brief Wraps a value into a repeating interval.
		 * \tparam T Floating-point type of the arguments and result.
		 * \param value Value to wrap.
		 * \param length Period of the interval.
		 * \return The floor-based remainder or zero if length is zero.
		 */
		template <typename T, _internal::cpp::enable_if_floating_point_t<T> = true>
		CCM_ALWAYS_INLINE constexpr T repeat(T value, T length) noexcept
		{
			if (_internal::support::fp::FPBits<T>(length).is_zero())
			{
				return T(0);
			}

			return ext::unsafe::repeat(value, length);
		}

		/**
		 * \}
		 */
	} // namespace ext

CCM_END_NAMESPACE

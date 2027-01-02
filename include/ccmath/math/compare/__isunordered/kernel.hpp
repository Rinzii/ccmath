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
#include "../../../__internal/config/abi.hpp"
#include "../../../__internal/predef/attributes/always_inline.hpp"
#include "../../../__internal/predef/unlikely.hpp"
#include "../../../__internal/support/fp/range_result.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace gen
	{
		template <class T>
		[[nodiscard]] CCM_ALWAYS_INLINE constexpr bool isunordered_gen(T x, T y) noexcept
		{
			using Bits = support::fp::FPBits<T>;
			const Bits a(x), b(y);
			if (CCM_UNLIKELY(a.is_nan() || b.is_nan()))
			{
				if (a.is_signaling_nan() || b.is_signaling_nan())
				{
					support::fenv::raise_except_if_required(CCM_FE_INVALID);
				}

				return true;
			}

			return false;
		}

		// Comparing the encodings also works with DAZ enabled. Only min and max need to distinguish signed zeros.
		template <bool SeparateZero, class T>
		[[nodiscard]] CCM_ALWAYS_INLINE constexpr auto order_key(support::fp::FPBits<T> bits) noexcept
		{
			using Bits		 = support::fp::FPBits<T>;
			using U			 = typename Bits::storage_type;
			constexpr U sign = Bits::sign_mask;
			const U mag		 = bits.magnitude_rank();
			const U mask	 = bits.is_neg() ? ~U(0) : U(0);
			if constexpr (SeparateZero)
			{
				return sign + (mag ^ mask);
			}
			else
			{
				return sign + ((mag ^ mask) - mask);
			}
		}

		template <bool Minimum, class T>
		[[nodiscard]] CCM_ALWAYS_INLINE constexpr T extremum(T x, T y) noexcept
		{
			using Bits = support::fp::FPBits<T>;
			const Bits a(x), b(y);
			if (CCM_UNLIKELY(a.is_nan() || b.is_nan()))
			{
				if (a.is_nan() && b.is_nan())
				{
					return support::fp::nan_from_inputs(x, y);
				}

				if (a.is_signaling_nan() || b.is_signaling_nan())
				{
					support::fenv::raise_except_if_required(CCM_FE_INVALID);
				}

				return a.is_nan() ? y : x;
			}

			const auto left = order_key<true>(a), right = order_key<true>(b);
			return (Minimum ? left < right : left > right) ? x : y;
		}
	} // namespace gen

CCM_END_INTERNAL_NAMESPACE

/// \endcond

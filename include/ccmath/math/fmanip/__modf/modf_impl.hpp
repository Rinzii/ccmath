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
#include "../../../__internal/cpp/limits.hpp"
#include "../../../__internal/cpp/type_traits.hpp"
#include "../../../__internal/math/nearest/integral_round.hpp"
#include "../../../__internal/predef/attributes/never_inline.hpp"
#include "../../../__internal/support/cmath_result.hpp"
#include "../../../__internal/support/fp/fp_bits.hpp"
#include "../../../__internal/support/fp/range_result.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace impl
	{
		template <typename T>
		CCM_NEVER_INLINE constexpr T modf_nonfinite(T x, T * iptr) noexcept
		{
			using Bits = support::fp::FPBits<T>;
			const Bits bits(x);
			*iptr = bits.is_nan() ? support::fp::nan_from_inputs(x) : x;
			return bits.is_inf() ? Bits::zero(bits.sign()).get_val() : *iptr;
		}

		template <typename T>
		constexpr T modf_impl(T x, T * iptr) noexcept
		{
			using Bits = support::fp::FPBits<T>;
			const Bits bits(x);
			if (CCM_UNLIKELY(bits.is_inf_or_nan()))
			{
				return modf_nonfinite(x, iptr);
			}

			if (CCM_UNLIKELY(bits.get_biased_exponent() == 0))
			{
				*iptr = Bits::zero(bits.sign()).get_val();
				return x;
			}

			const T whole = rt::fixed_round<support::fp::rounding_mode::eTowardZero>(x);
			*iptr		  = whole;
			Bits frac(x - whole);
			frac.set_sign(bits.sign());
			return frac.get_val();
		}

		template <typename Input, typename T>
		constexpr T modf_impl(Input x, T * iptr) noexcept
		{
			if constexpr (cpp::is_floating_point_v<Input> && cpp::numeric_limits<Input>::digits > cpp::numeric_limits<T>::digits)
			{
				if (support::fp::FPBits<Input>{x}.is_nan())
				{
					*iptr = support::fp::nan_from_inputs(T{0}, x);
					return *iptr;
				}

				return modf_impl(static_cast<T>(x), iptr);
			}
			else
			{
				return modf_impl(support::cmath_promote<T>(x), iptr);
			}
		}
	} // namespace impl

CCM_END_INTERNAL_NAMESPACE

/// \endcond

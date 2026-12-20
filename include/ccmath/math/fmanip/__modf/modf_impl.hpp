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

#include "../../../__internal/predef/attributes/never_inline.hpp"
#include "../../../__internal/predef/unlikely.hpp"
#include "../../../__internal/support/fp/fp_bits.hpp"
#include "../../../__internal/support/fp/range_result.hpp"
#include "../../../__internal/support/is_constant_evaluated.hpp"
#include "../../nearest/__trunc/kernel.hpp"
#include "../../nearest/__trunc/policy.hpp"

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::impl
{

	template <typename T>
	CCM_NEVER_INLINE constexpr T modf_nonfinite(T x, T * iptr) noexcept
	{
		using Bits = support::fp::FPBits<T>;
		const Bits bits(x);
		if constexpr (support::fp::deterministic_math)
		{
			*iptr = support::fp::deterministic_result(x, x);
		}
		else
		{
			*iptr = support::is_constant_evaluated() ? x : x + x;
		}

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

		const T whole = support::is_constant_evaluated() ? gen::trunc_gen(x) : rt::trunc_rt(x);
		*iptr		  = whole;
		return whole == x ? Bits::zero(bits.sign()).get_val() : x - whole;
	}

} // namespace ccm::_internal::impl

/// \endcond

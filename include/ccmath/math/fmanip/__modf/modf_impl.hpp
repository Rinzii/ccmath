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

#include "ccmath/__internal/predef/unlikely.hpp"
#include "ccmath/__internal/support/fp/fp_bits.hpp"
#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/math/compare/__isinf/kernel.hpp"
#include "ccmath/math/compare/__isnan/kernel.hpp"
#include "ccmath/math/nearest/__trunc/kernel.hpp"
#include "ccmath/math/nearest/__trunc/policy.hpp"

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::impl
{

	template <typename T>
	constexpr T modf_impl(T x, T * iptr) noexcept
	{
		using fp_bits_t = support::fp::FPBits<T>;

		if (CCM_UNLIKELY(gen::isnan_gen(x)))
		{
			*iptr = x;
			return x;
		}

		if (CCM_UNLIKELY(gen::isinf_gen(x)))
		{
			*iptr = x;
			return fp_bits_t::zero(fp_bits_t(x).sign()).get_val();
		}

		if (CCM_UNLIKELY(x == T{}))
		{
			*iptr = x;
			return x;
		}

		*iptr		 = support::is_constant_evaluated() ? gen::trunc_gen(x) : rt::trunc_rt(x);
		T fractional = x - *iptr;

		if (fractional == T{})
		{
			fractional = fp_bits_t::zero(fp_bits_t(x).sign()).get_val();
		}

		return fractional;
	}

} // namespace ccm::_internal::impl

/// \endcond

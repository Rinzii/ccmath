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
#include "ccmath/math/basic/__fabs/kernel.hpp"
#include "ccmath/math/basic/__fabs/policy.hpp"
#include "ccmath/math/compare/__isinf/kernel.hpp"
#include "ccmath/math/compare/__isnan/kernel.hpp"
#include "ccmath/math/power/__sqrt/kernel.hpp"
#include "ccmath/math/power/__sqrt/policy.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::impl
{

	template <typename T>
	constexpr T hypot_impl(T x, T y) noexcept
	{
		using fp_bits_t = support::fp::FPBits<T>;

		if (CCM_UNLIKELY(gen::isinf_gen(x) || gen::isinf_gen(y)))
		{
			return fp_bits_t::inf().get_val();
		}

		if (CCM_UNLIKELY(gen::isnan_gen(x)))
		{
			return x + y;
		}

		if (CCM_UNLIKELY(gen::isnan_gen(y)))
		{
			return x + y;
		}

		x = support::is_constant_evaluated() ? gen::abs(x) : rt::fabs_rt(x);
		y = support::is_constant_evaluated() ? gen::abs(y) : rt::fabs_rt(y);

		if (CCM_UNLIKELY(x == static_cast<T>(0) && y == static_cast<T>(0)))
		{
			return static_cast<T>(0);
		}

		if (y > x)
		{
			const T tmp = x;
			x			= y;
			y			= tmp;
		}

		const T ratio = y / x;
		const T scale = static_cast<T>(1) + (ratio * ratio);
		return x * (support::is_constant_evaluated() ? gen::sqrt_gen(scale) : rt::sqrt_rt(scale));
	}

} // namespace ccm::_internal::impl

/// \endcond

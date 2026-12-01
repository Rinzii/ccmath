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
#include "ccmath/math/expo/__exp/kernel.hpp"
#include "ccmath/math/expo/__log/kernel.hpp"

#include <limits>
#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::impl
{

	template <typename T>
	constexpr T cbrt_impl(T x) noexcept
	{
		using fp_bits_t = support::fp::FPBits<T>;

		fp_bits_t const bits(x);

		if (CCM_UNLIKELY(bits.is_nan()))
		{
			return x;
		}

		if (CCM_UNLIKELY(bits.is_inf()))
		{
			return x;
		}

		if (CCM_UNLIKELY(bits.is_zero()))
		{
			return x;
		}

		const bool negative = bits.is_neg();
		const T ax			= support::is_constant_evaluated() ? gen::abs(x) : rt::fabs_rt(x);

		T y			 = gen::exp_gen(gen::log_gen(ax) / static_cast<T>(3));
		const T y_sq = y * y;
		y			 = ((static_cast<T>(2) * y) + (ax / y_sq)) / static_cast<T>(3);

		return negative ? -y : y;
	}

} // namespace ccm::_internal::impl

/// \endcond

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

#include "../../../__internal/math/expo/exp_double_impl.hpp"
#include "../../../__internal/math/expo/exp_float_impl.hpp"
#include "../../../__internal/math/expo/long_double_impl.hpp"
#include "../../../__internal/support/fp/fp_bits.hpp"

#include <limits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal
{

	constexpr float expm1_float(float num) noexcept
	{
		return impl::expm1_float_impl(num);
	}

	constexpr double expm1_double(double num) noexcept
	{
		return impl::expm1_double_impl(num);
	}

	[[nodiscard]] constexpr long double expm1_long_double(long double num) noexcept
	{
		if constexpr (impl::extended::digits > std::numeric_limits<double>::digits)
		{
			return impl::extended::exponential({num, 0.0L}, impl::extended::ExpKind::minus_one);
		}

#ifndef CCM_CONFIG_DETERMINISTIC
		if (support::fp::FPBits<long double>(num).is_finite() && num <= -512.0L)
		{
			return impl::expm1_large_negative<long double>();
		}
#endif
		return static_cast<long double>(expm1_double(static_cast<double>(num)));
	}

} // namespace ccm::_internal

/// \endcond

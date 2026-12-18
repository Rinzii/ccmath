/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

// Parts of this code was borrowed from the LLVM Project,
// under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#pragma once

#include "../../predef/optimization.hpp" // IWYU pragma: keep
#include "../../predef/unlikely.hpp"	 // IWYU pragma: keep
#include "../is_constant_evaluated.hpp"

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::support::fp
{

	constexpr float nearest_integer(float x)
	{
		// Center small inputs in the unit-spaced range so both signs use the same offset.
		float offset = 0x1.8p23F;
		if (CCM_UNLIKELY(!(x >= -0x1p22F && x <= 0x1p22F)))
		{
			if (!(x < 0x1p23F && x > -0x1p23F))
			{
				return x;
			}

			offset = x < 0.0F ? -0x1.0p23F : 0x1.0p23F;
		}

		const float r = (x + offset) - offset;

#ifndef CCM_MATH_HAS_ASSUME_ROUND_NEAREST_ONLY
		// If we are not in a constant evaluated context, we can correct for non-default rounding modes at runtime.
		if (!is_constant_evaluated())
		{
			constexpr float round_increment = 1.0F; // Increment for rounding correction
			constexpr float round_threshold = 0.5F; // Threshold for correcting rounding modes at runtime
			const float diff				= x - r;

			// Correct for non-default rounding modes at runtime
			if (CCM_UNLIKELY(diff > round_threshold))
			{
				return r + round_increment;
			}

			if (CCM_UNLIKELY(diff < -round_threshold))
			{
				return r - round_increment;
			}
		}
#endif

		return r;
	}

	constexpr double nearest_integer(double x)
	{
		// Center small inputs in the unit-spaced range so both signs use the same offset.
		double offset = 0x1.8p52;
		if (CCM_UNLIKELY(!(x >= -0x1p51 && x <= 0x1p51)))
		{
			if (!(x < 0x1p52 && x > -0x1p52))
			{
				return x;
			}

			offset = x < 0.0 ? -0x1.0p52 : 0x1.0p52;
		}

		const double r = (x + offset) - offset;

#ifndef CCM_MATH_HAS_ASSUME_ROUND_NEAREST_ONLY
		// If we are not in a constant evaluated context, we can correct for non-default rounding modes at runtime.
		if (!is_constant_evaluated())
		{
			constexpr double round_increment = 1.0F; // Increment for rounding correction
			constexpr double round_threshold = 0.5F; // Threshold for correcting rounding modes at runtime
			const double diff				 = x - r;

			// Correct for non-default rounding modes at runtime
			if (CCM_UNLIKELY(diff > round_threshold))
			{
				return r + round_increment;
			}

			if (CCM_UNLIKELY(diff < -round_threshold))
			{
				return r - round_increment;
			}
		}
#endif

		return r;
	}

} // namespace ccm::_internal::support::fp

/// \endcond

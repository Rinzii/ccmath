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

#include "../../config/abi.hpp"
#include "../../predef/optimization.hpp" // IWYU pragma: keep
#include "../../predef/unlikely.hpp"	 // IWYU pragma: keep
#include "../is_constant_evaluated.hpp"
#include "fp_bits.hpp"
#include "narrow_eval.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace support::fp
	{
		template <typename T>
		constexpr T nearest_integer_with_offset(T x, T offset)
		{
			const T r = narrow_eval(x + offset) - offset;

			// An extended sum can round twice even in round-to-nearest mode.
#ifdef CCM_MATH_HAS_ASSUME_ROUND_NEAREST_ONLY
			if constexpr (has_excess_precision<T>)
#endif
			{
				if (!is_constant_evaluated() && CCM_UNLIKELY(FPBits<T>::abs_value(x - r) >= T{0.5}))
				{
					if (x > r + T{0.5})
					{
						return r + T{1};
					}

					if (x < r - T{0.5})
					{
						return r - T{1};
					}
				}
			}

			return r;
		}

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

			return nearest_integer_with_offset(x, offset);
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

			return nearest_integer_with_offset(x, offset);
		}
	} // namespace support::fp

CCM_END_INTERNAL_NAMESPACE

/// \endcond

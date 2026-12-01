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

#include "ccmath/math/basic/__fabs/kernel.hpp"
#include "ccmath/math/compare/__isnan/kernel.hpp"
#include "ccmath/math/compare/__signbit/kernel.hpp"

#include <limits>
#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::gen
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T copysign_gen(T mag, T sgn) noexcept
	{
		if (isnan_gen(mag) || isnan_gen(sgn))
		{
			if (signbit_gen(sgn))
			{
				return -std::numeric_limits<T>::quiet_NaN();
			}

			return std::numeric_limits<T>::quiet_NaN();
		}

		const T sign_bit = signbit_gen(sgn) ? static_cast<T>(-1) : static_cast<T>(1);
		return abs(mag) * sign_bit;
	}

} // namespace ccm::_internal::gen

/// \endcond

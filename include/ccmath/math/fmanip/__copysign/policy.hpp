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

#include "ccmath/__internal/math/policy/type_split.hpp"
#include "ccmath/__internal/support/fp/fp_bits.hpp"
#include "ccmath/math/compare/__isnan/kernel.hpp"
#include "ccmath/math/compare/__signbit/kernel.hpp"
#include "ccmath/math/fmanip/__copysign/builtin.hpp"

#include <limits>
#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	namespace detail
	{
		template <typename T>
		[[nodiscard]] inline T copysign_scalar(T mag, T sgn) noexcept
		{
			if (gen::isnan_gen(mag) || gen::isnan_gen(sgn))
			{
				if (gen::signbit_gen(sgn))
				{
					return -std::numeric_limits<T>::quiet_NaN();
				}

				return std::numeric_limits<T>::quiet_NaN();
			}

			const T sign_bit = gen::signbit_gen(sgn) ? static_cast<T>(-1) : static_cast<T>(1);
			return support::fp::FPBits<T>(mag).abs().get_val() * sign_bit;
		}
	} // namespace detail

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	[[nodiscard]] inline T copysign_rt(T x, T y) noexcept
	{
		if constexpr (builtin::has_runtime_copysign<T>)
		{
			return builtin::copysign_rt(x, y);
		}
		else
		{
			return detail::copysign_scalar(x, y);
		}
	}

} // namespace ccm::_internal::rt

/// \endcond

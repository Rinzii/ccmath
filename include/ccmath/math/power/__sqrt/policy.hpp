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

#include "../../../__internal/math/accel/simd.hpp"
#include "../../../__internal/predef/unlikely.hpp"
#include "../../../__internal/support/fenv/fenv_support.hpp"
#include "../../../__internal/support/fp/fp_bits.hpp"
#include "../../../__internal/support/fp/range_result.hpp"
#include "builtin.hpp"
#include "kernel.hpp"

#include <cerrno>
#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T>
	inline constexpr bool has_simd_sqrt = SimdMath<T>::available;

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	T sqrt_rt(T num)
	{
		if constexpr (has_simd_sqrt<T>)
		{
			const support::fp::FPBits<T> bits(num);
			if (CCM_UNLIKELY(bits.is_neg() && !bits.is_zero() && !bits.is_nan()))
			{
				support::fenv::set_errno_if_required(EDOM);
			}

			return SimdMath<T>::sqrt(simd_input(num));
		}
		else if constexpr (builtin::has_runtime_sqrt<T>)
		{
			return support::fp::deterministic_result(builtin::sqrt_rt(num), num);
		}
		else
		{
			return gen::sqrt_gen<T>(num);
		}
	}

} // namespace ccm::_internal::rt

/// \endcond

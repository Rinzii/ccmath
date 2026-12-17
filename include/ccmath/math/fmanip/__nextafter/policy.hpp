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
#include "../../../__internal/support/fp/fp_bits.hpp"
#include "builtin.hpp"
#include "kernel.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	[[nodiscard]] T nextafter_rt(T x, T y) noexcept
	{
		if constexpr (SimdMath<T>::available)
		{
			using Bits = support::fp::FPBits<T>;
			const Bits bits(x);
			const auto magnitude = bits.abs().uintval();
			if (magnitude > Bits::min_normal().uintval() && magnitude < Bits::max_normal().uintval() && !Bits{y}.is_nan())
			{
				const int step = (x < y) == bits.is_pos() ? 1 : -1;
				return x == y ? y : SimdMath<T>::template add_bits<0>(simd_input(x), step);
			}
		}

#ifdef _WIN32
		// The UCRT function can raise FE_UNDERFLOW for a normal result.
		constexpr bool use_builtin = support::fp::get_fp_type<T>() == support::fp::FPType::eBinary80;
#else
		constexpr bool use_builtin = true;
#endif

		if constexpr (builtin::has_runtime_nextafter<T> && use_builtin)
		{
			return builtin::nextafter_rt(x, y);
		}
		else
		{
			return gen::nextafter_gen(x, y);
		}
	}

} // namespace ccm::_internal::rt

/// \endcond

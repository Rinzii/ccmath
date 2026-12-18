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

#include "../../../__internal/config/compiler/gcc.hpp"
#include "../../../__internal/math/accel/simd.hpp"
#include "../../../__internal/math/nearest/trunc_scalar.hpp"
#include "builtin.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	[[nodiscard]] T trunc_rt(T num) noexcept
	{
		if constexpr (SimdMath<T>::use_rounding_intrinsics)
		{
			return SimdMath<T>::trunc(simd_input(num));
		}
#ifndef CCMATH_COMPILER_GCC
		else if constexpr (builtin::has_runtime_trunc<T>)
		{
			return builtin::trunc_rt(num);
		}
#endif
		else
		{
			return detail::trunc_scalar(num);
		}
	}

} // namespace ccm::_internal::rt

/// \endcond

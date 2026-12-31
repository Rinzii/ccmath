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

#include "../../../__internal/config/abi.hpp"
#include "../../../__internal/cpp/type_traits.hpp"
#include "../../../__internal/support/fp/fp_bits.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace gen
	{
		template <typename T>
		constexpr auto abs(T num) -> cpp::enable_if_t<cpp::is_floating_point_v<T> && cpp::is_signed_v<T>, T>
		{
			return support::fp::FPBits<T>::abs_value(num);
		}
	} // namespace gen

CCM_END_INTERNAL_NAMESPACE

/// \endcond

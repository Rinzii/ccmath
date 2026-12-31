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
		template <typename T, cpp::enable_if_floating_point_t<T> = true>
		constexpr bool isnan_gen(T num) noexcept
		{
			using FPBits_t = typename support::fp::FPBits<T>;
			const FPBits_t num_bits(num);
			return num_bits.is_nan();
		}
	} // namespace gen

CCM_END_INTERNAL_NAMESPACE

/// \endcond

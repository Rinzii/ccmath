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

#include "../config/abi.hpp"

CCM_BEGIN_INTERNAL_NAMESPACE

	namespace support::traits
	{
		template <typename T, T Value>
		struct integral_constant
		{
			using value_type		 = T;
			using type				 = integral_constant;
			static constexpr T value = Value;

			constexpr operator value_type() const noexcept
			{
				return value;
			}

			constexpr value_type operator()() const noexcept
			{
				return value;
			}
		};

		template <bool Value>
		using bool_constant = integral_constant<bool, Value>;

		using true_type	 = bool_constant<true>;
		using false_type = bool_constant<false>;
	} // namespace support::traits

CCM_END_INTERNAL_NAMESPACE

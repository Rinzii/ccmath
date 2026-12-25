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

#include "../../../__internal/support/is_constant_evaluated.hpp"
#include "builtin.hpp"
#include "kernel.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal
{
	namespace rt
	{
		template <typename T, std::enable_if_t<std::is_same_v<T, float> || std::is_same_v<T, double>, bool> = true>
		[[nodiscard]] bool issubnormal_rt(const T & num) noexcept
		{
			if constexpr (builtin::has_runtime_issubnormal<T>)
			{
				return builtin::issubnormal_rt(num);
			}
			else
			{
				return gen::issubnormal_gen(num);
			}
		}
	} // namespace rt

	// Uses the builtin where it was detected for the kind of evaluation, and the portable kernel otherwise.
	template <typename T, std::enable_if_t<std::is_same_v<T, float> || std::is_same_v<T, double>, bool> = true>
	[[nodiscard]] constexpr bool issubnormal_impl(const T & num) noexcept
	{
		if (support::is_constant_evaluated())
		{
			if constexpr (builtin::has_constexpr_issubnormal<T>)
			{
				return builtin::issubnormal_ct(num);
			}
			else
			{
				return gen::issubnormal_gen(num);
			}
		}

		return rt::issubnormal_rt(num);
	}
} // namespace ccm::_internal

/// \endcond

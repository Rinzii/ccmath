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

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace predef::internal
	{
		template <typename T>
		constexpr bool expects_bool_condition(T) noexcept = delete;

		constexpr bool expects_bool_condition(bool value) noexcept
		{
			return value;
		}
	} // namespace predef::internal

CCM_END_INTERNAL_NAMESPACE

#if defined(__GNUC__) || defined(__clang__)
	#define CCM_DETAIL_EXPECT_BOOL(x, expected) static_cast<bool>(__builtin_expect(::ccm::_internal::predef::internal::expects_bool_condition((x)), expected))
#else
	#define CCM_DETAIL_EXPECT_BOOL(x, expected) ::ccm::_internal::predef::internal::expects_bool_condition((x))
#endif // defined(__GNUC__) || defined(__clang__)

/// \endcond

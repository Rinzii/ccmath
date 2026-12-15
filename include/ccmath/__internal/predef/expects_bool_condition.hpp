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

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::predef::internal
{

	template <typename T>
	constexpr bool expects_bool_condition(T) noexcept = delete;

	template <>
	constexpr bool expects_bool_condition<bool>(bool value) noexcept
	{
		return value;
	}

} // namespace ccm::_internal::predef::internal

#if defined(__GNUC__) || defined(__clang__)
	#define CCM_DETAIL_EXPECT_BOOL(x, expected) static_cast<bool>(__builtin_expect(::ccm::_internal::predef::internal::expects_bool_condition((x)), expected))
#else
	#define CCM_DETAIL_EXPECT_BOOL(x, expected) ::ccm::_internal::predef::internal::expects_bool_condition((x))
#endif // defined(__GNUC__) || defined(__clang__)

/// \endcond

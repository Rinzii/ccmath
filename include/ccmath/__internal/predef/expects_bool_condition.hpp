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

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::predef::internal
{

	template <typename T, std::enable_if_t<std::is_same_v<T, bool>, bool> = true>
	constexpr bool expects_bool_condition(T value, [[maybe_unused]] bool expected)
	{
#if defined(__GNUC__) || defined(__clang__)
		return __builtin_expect(value, expected);
#else
		return value;
#endif // defined(__GNUC__) || defined(__clang__)
	}

} // namespace ccm::_internal::predef::internal

/// \endcond

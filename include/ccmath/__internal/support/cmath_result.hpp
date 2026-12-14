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

namespace ccm::_internal::support
{
	template <typename Result, typename... Args>
	using enable_if_arithmetic_t = std::enable_if_t<(std::is_arithmetic_v<Args> && ...), Result>;

	template <typename T>
	using cmath_promote_t = std::conditional_t<std::is_integral_v<T>, double, std::remove_cv_t<T>>;

	template <typename... Args>
	using cmath_result_t = enable_if_arithmetic_t<std::common_type_t<cmath_promote_t<Args>...>, Args...>;
} // namespace ccm::_internal::support

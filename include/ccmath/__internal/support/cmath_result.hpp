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
	template <typename... Args>
	using cmath_result_t = std::common_type_t<std::conditional_t<std::is_integral_v<Args>, double, std::remove_cv_t<Args>>...>;

	template <typename... Args>
	using enable_if_arithmetic_t = std::enable_if_t<(std::is_arithmetic_v<Args> && ...), bool>;
} // namespace ccm::_internal::support

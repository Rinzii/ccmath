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

#include "ccmath/math/compare/__isinf/kernel.hpp"

#include <limits>
#include <type_traits>

namespace ccm
{

	/**
	 * \brief Checks if the given number is infinite.
	 * \tparam T The type of the number to check.
	 * \param num The number to check.
	 * \return True if the number is infinite, false otherwise.
	 */
	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
	constexpr bool isinf(T num) noexcept
	{
		return _internal::gen::isinf_gen(num);
	}

	/**
	 * \brief Checks if the given number is infinite.
	 * \tparam Integer The type of the integer to check.
	 * \return True if the number is infinite, false otherwise.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr bool isinf(Integer /* num */) noexcept
	{
		return false; // Integers cannot be infinite
	}

} // namespace ccm

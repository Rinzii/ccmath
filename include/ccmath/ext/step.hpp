/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

/**
 * \file ccmath/ext/step.hpp
 * \ingroup ext
 * \brief Threshold comparisons with a numeric result.
 */

#pragma once

#include <type_traits>

namespace ccm::ext
{
	/**
	 * \addtogroup ext
	 * \{
	 */

	/**
	 * \brief Evaluates a step at a threshold.
	 * \tparam T Arithmetic type other than bool.
	 * \param edge Threshold.
	 * \param value Value to compare with the threshold.
	 * \return Zero if value is less than edge or one otherwise.
	 */
	template <typename T, std::enable_if_t<std::is_arithmetic_v<T> && !std::is_same_v<T, bool>, bool> = true>
	constexpr T step(T edge, T value) noexcept
	{
		return value < edge ? T(0) : T(1);
	}

	/**
	 * \}
	 */

} // namespace ccm::ext

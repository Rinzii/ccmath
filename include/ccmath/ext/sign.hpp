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
 * \file ccmath/ext/sign.hpp
 * \ingroup ext
 * \brief Sign of a number relative to zero.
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
	 * \brief Compares a number with zero.
	 * \tparam T Arithmetic type other than bool.
	 * \param value Number to classify.
	 * \return Minus one for a negative value, one for a positive value, and zero otherwise.
	 */
	template <typename T, std::enable_if_t<std::is_arithmetic_v<T> && !std::is_same_v<T, bool>, bool> = true>
	constexpr T sign(T value) noexcept
	{
		return static_cast<T>((T(0) < value) - (value < T(0)));
	}

	/**
	 * \}
	 */

} // namespace ccm::ext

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
 * \file ccmath/math/compare/isinf.hpp
 * \ingroup compare
 * \brief Detection of positive and negative infinity.
 */

#pragma once

#include "ccmath/math/compare/__isinf/kernel.hpp"

#include <limits>
#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup compare
	 * \{
	 */

	/**
	 * \brief Tests whether a value is infinite.
	 * \tparam T Floating-point type of the argument.
	 * \param num Value to classify.
	 * \return true for either infinity, false for every finite value and NaN.
	 */
	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
	constexpr bool isinf(T num) noexcept
	{
		return _internal::gen::isinf_gen(num);
	}

	/**
	 * \brief Tests an integer for infinity.
	 * \tparam Integer Integer type of the argument.
	 * \param num Integer to test.
	 * \return false for every integer.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr bool isinf([[maybe_unused]] Integer num) noexcept
	{
		return false; // Integers cannot be infinite
	}

	/**
	 * \}
	 */

} // namespace ccm

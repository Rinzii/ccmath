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
 * \file ccmath/math/compare/signbit.hpp
 * \ingroup compare
 * \brief Sign tests for floating-point numbers and integers.
 */

#pragma once

#include "ccmath/math/compare/__signbit/kernel.hpp"

#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup compare
	 * \{
	 */

	/**
	 * \brief Reads the sign bit of a floating-point value.
	 * \tparam T Floating-point type of the argument.
	 * \param num Value whose sign is tested.
	 * \return true if the sign bit is set, including for negative zero.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr bool signbit(T num) noexcept
	{
		return _internal::gen::signbit_gen(num);
	}

	/**
	 * \brief Tests whether a signed integer is negative.
	 * \tparam Integer Signed integer type.
	 * \param num Integer to test.
	 * \return true if num is less than zero, false otherwise.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer> && std::is_signed_v<Integer>, bool> = true>
	constexpr bool signbit(Integer num) noexcept
	{
		// There is no concept of -0 for integers. So we can just check if the number is less than 0.
		return num < 0;
	}

	/**
	 * \brief Tests the sign of an unsigned integer.
	 * \tparam Unsigned Unsigned integer type.
	 * \param num Integer to test.
	 * \return false for every unsigned integer.
	 */
	template <typename Unsigned, std::enable_if_t<std::is_integral_v<Unsigned> && !std::is_signed_v<Unsigned>, bool> = true>
	constexpr bool signbit([[maybe_unused]] Unsigned num) noexcept
	{
		// If the number is unsigned, then it can't be negative.
		return false;
	}

	/**
	 * \}
	 */

} // namespace ccm

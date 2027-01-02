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

#include "../../__internal/config/abi.hpp"
#include "../../__internal/cpp/type_traits.hpp"
#include "__signbit/kernel.hpp"

CCM_BEGIN_NAMESPACE
	/**
	 * \addtogroup compare
	 * \{
	 */

	/**
	 * \brief Reads the sign bit of a floating-point value.
	 */
	template <typename T, _internal::cpp::enable_if_floating_point_t<T> = true>
	constexpr bool signbit(T num) noexcept
	{
		return _internal::gen::signbit_gen(num);
	}

	/**
	 * \brief Tests whether a signed integer is negative.
	 */
	template <typename Integer, _internal::cpp::enable_if_signed_integer_t<Integer> = true>
	constexpr bool signbit(Integer num) noexcept
	{
		// There is no concept of -0 for integers. So we can just check if the number is less than 0.
		return num < 0;
	}

	/**
	 * \brief Tests the sign of an unsigned integer.
	 */
	template <typename Unsigned, _internal::cpp::enable_if_unsigned_integer_t<Unsigned> = true>
	constexpr bool signbit([[maybe_unused]] Unsigned num) noexcept
	{
		// If the number is unsigned, then it can't be negative.
		return false;
	}

	/**
	 * \}
	 */

CCM_END_NAMESPACE

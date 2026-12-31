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
 * \file ccmath/math/compare/isnormal.hpp
 * \ingroup compare
 * \brief Classification of normal floating-point values.
 */

#pragma once

#include "../../__internal/config/abi.hpp"
#include "../../__internal/cpp/type_traits.hpp"
#include "../../__internal/support/fp/fp_bits.hpp"

CCM_BEGIN_NAMESPACE
	/**
	 * \addtogroup compare
	 * \{
	 */

	/**
	 * \brief Tests whether a value is normal.
	 * \tparam T Floating-point type of the argument.
	 * \param num Value to classify.
	 * \return true for finite values with magnitude at least the smallest positive normal value.
	 */
	template <typename T, _internal::cpp::enable_if_non_integral_t<T> = true>
	constexpr bool isnormal(T num) noexcept
	{
		// Keep the comparison for signaling NaNs.
		return num != static_cast<T>(0) && _internal::support::fp::FPBits<T>(num).is_normal();
	}

	/**
	 * \brief Tests whether an integer is nonzero.
	 * \tparam Integer Integer type of the argument.
	 * \param num Integer to test.
	 * \return false for zero and true for every other integer.
	 */
	template <typename Integer, _internal::cpp::enable_if_integral_t<Integer> = true>
	constexpr bool isnormal(Integer num) noexcept
	{
		return num != static_cast<Integer>(0);
	}

	/**
	 * \}
	 */

CCM_END_NAMESPACE

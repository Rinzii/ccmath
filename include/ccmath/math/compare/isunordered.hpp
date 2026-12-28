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
 * \file ccmath/math/compare/isunordered.hpp
 * \ingroup compare
 * \brief Detection of unordered comparisons.
 */

#pragma once

#include "../../__internal/support/cmath_result.hpp"
#include "__isunordered/kernel.hpp"

#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup compare
	 * \{
	 */

	/**
	 * \brief Tests whether either operand is a NaN.
	 * \tparam T Floating-point type of both operands.
	 * \param x Left operand.
	 * \param y Right operand.
	 * \return true if x or y is a NaN, false otherwise.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	CCM_ALWAYS_INLINE constexpr bool isunordered(T x, T y) noexcept
	{
		return _internal::gen::isunordered_gen(x, y);
	}

	/**
	 * \brief Tests two integers for an unordered comparison.
	 * \tparam Integer Integer type of both operands.
	 * \param x Left integer operand.
	 * \param y Right integer operand.
	 * \return false because any two integers are ordered.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr bool isunordered([[maybe_unused]] Integer x, [[maybe_unused]] Integer y) noexcept
	{
		return false; // All integers are ordered
	}

	/**
	 * \brief Tests arithmetic operands for an unordered comparison.
	 * \tparam T Arithmetic type of x.
	 * \tparam U Arithmetic type of y.
	 * \param x Left operand.
	 * \param y Right operand.
	 * \return true if either operand is a NaN after conversion to the common type.
	 */
	template <typename T, typename U>
	constexpr auto isunordered(T x, U y) noexcept -> _internal::support::enable_if_arithmetic_t<bool, T, U>
	{
		using shared_type = _internal::support::cmath_result_t<T, U>;
		return ccm::isunordered(_internal::support::cmath_promote<shared_type>(x), _internal::support::cmath_promote<shared_type>(y));
	}

	/**
	 * \}
	 */

} // namespace ccm

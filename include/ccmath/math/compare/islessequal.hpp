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
 * \file ccmath/math/compare/islessequal.hpp
 * \ingroup compare
 * \brief Less-than-or-equal comparison for arithmetic arguments.
 */

#pragma once

#include "../../__internal/support/cmath_result.hpp"
#include "__islessequal/builtin.hpp"
#include "__isunordered/kernel.hpp"

#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup compare
	 * \{
	 */

	/**
	 * \brief Tests whether x is less than or equal to y.
	 * \tparam T Floating-point type of both operands.
	 * \param x Left operand.
	 * \param y Right operand.
	 * \return true if x is less than or equal to y, false otherwise.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr bool islessequal(T x, T y) noexcept
	{
		if constexpr (_internal::builtin::has_constexpr_islessequal<T>)
		{
			return _internal::builtin::islessequal_ct(x, y);
		}
		else
		{
			return !_internal::gen::isunordered_gen(x, y) && (x <= y);
		}
	}

	/**
	 * \brief Compares the operands after conversion to a common floating-point type.
	 * \tparam Arithmetic1 Arithmetic type of x.
	 * \tparam Arithmetic2 Arithmetic type of y.
	 * \param x Left operand.
	 * \param y Right operand.
	 * \return true if x is less than or equal to y after conversion, false otherwise.
	 */
	template <typename Arithmetic1, typename Arithmetic2>
	constexpr auto islessequal(Arithmetic1 x, Arithmetic2 y) noexcept -> _internal::support::enable_if_arithmetic_t<bool, Arithmetic1, Arithmetic2>
	{
		using shared_type = _internal::support::cmath_result_t<Arithmetic1, Arithmetic2>;
		return ccm::islessequal(static_cast<shared_type>(x), static_cast<shared_type>(y));
	}

	/**
	 * \}
	 */

} // namespace ccm

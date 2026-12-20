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
 * \file ccmath/ext/repeat.hpp
 * \ingroup ext
 * \brief Periodic wrapping with a floor-based remainder.
 */

#pragma once

#include "../__internal/support/fp/range_result.hpp"
#include "../math/nearest/floor.hpp"

#include <type_traits>

namespace ccm::ext
{
	/**
	 * \addtogroup ext
	 * \{
	 */

	namespace unsafe
	{
		/**
		 * \ingroup ext_unsafe
		 * \brief Wraps a value without checking for a zero period.
		 * \tparam T Floating-point type of the arguments and result.
		 * \param value Value to wrap.
		 * \param length Period of the interval.
		 * \return The remainder after rounding the quotient down.
		 */
		template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
		constexpr T repeat(T value, T length) noexcept
		{
			return _internal::support::fp::deterministic_result(value - (ccm::floor(value / length) * length), value, length);
		}
	} // namespace unsafe

	/**
	 * \brief Wraps a value into a repeating interval.
	 * \tparam T Floating-point type of the arguments and result.
	 * \param value Value to wrap.
	 * \param length Period of the interval.
	 * \return The floor-based remainder or zero if length is zero.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T repeat(T value, T length) noexcept
	{
		if (length == T(0))
		{
			return T(0);
		}

		return ext::unsafe::repeat(value, length);
	}

	/**
	 * \}
	 */

} // namespace ccm::ext

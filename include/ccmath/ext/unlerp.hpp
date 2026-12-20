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
 * \file ccmath/ext/unlerp.hpp
 * \ingroup ext
 * \brief Unclamped inverse linear interpolation.
 */

#pragma once

#include "../__internal/support/fp/range_result.hpp"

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
		 * \brief Computes the interpolation parameter without checking for a zero interval length.
		 * \tparam T Floating-point type of the arguments and result.
		 * \param start First endpoint.
		 * \param end Second endpoint.
		 * \param value Value to locate.
		 * \return The relative position of value without clamping.
		 */
		template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
		constexpr T unlerp(T start, T end, T value) noexcept
		{
			return _internal::support::fp::deterministic_result((value - start) / (end - start), start, end, value);
		}
	} // namespace unsafe

	/**
	 * \brief Finds the position of a value relative to two endpoints.
	 * \tparam T Floating-point type of the arguments and result.
	 * \param start First endpoint.
	 * \param end Second endpoint.
	 * \param value Value to locate.
	 * \return The unclamped parameter or zero for an interval of zero length.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T unlerp(T start, T end, T value) noexcept
	{
		const T length = end - start;

		if (length == T(0))
		{
			return T(0);
		}

		return ext::unsafe::unlerp(start, end, value);
	}

	/**
	 * \}
	 */

} // namespace ccm::ext

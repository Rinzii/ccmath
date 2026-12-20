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
 * \file ccmath/ext/cubic.hpp
 * \ingroup ext
 * \brief Cubic interpolation between adjacent samples.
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

	/**
	 * \brief Interpolates between the middle two of four samples.
	 * \tparam T Floating-point type of the arguments and result.
	 * \param y0 Sample before the interval.
	 * \param y1 Value at the start of the interval.
	 * \param y2 Value at the end of the interval.
	 * \param y3 Sample after the interval.
	 * \param t Interpolation parameter.
	 * \return The cubic polynomial evaluated at t.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T cubic(T y0, T y1, T y2, T y3, T t)
	{
		const T a0 = y3 - y2 - y0 + y1;
		const T a1 = y0 - y1 - a0;
		const T a2 = y2 - y0;
		const T a3 = y1;

		const T t2 = t * t;

		return _internal::support::fp::deterministic_result((a0 * t * t2) + (a1 * t2) + (a2 * t) + a3, y0, y1, y2, y3, t);
	}

	/**
	 * \}
	 */

} // namespace ccm::ext

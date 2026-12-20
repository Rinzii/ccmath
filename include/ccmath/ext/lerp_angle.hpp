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
 * \file ccmath/ext/lerp_angle.hpp
 * \ingroup ext
 * \brief Linear interpolation along the shortest arc.
 */

#pragma once

#include "../__internal/support/fp/range_result.hpp"
#include "delta_angle.hpp"

#include <type_traits>

namespace ccm::ext
{
	/**
	 * \addtogroup ext
	 * \{
	 */

	/**
	 * \brief Interpolates between angles along the shortest arc.
	 * \tparam T Floating-point type of the arguments and result.
	 * \param start Starting angle in radians.
	 * \param end Target angle in radians.
	 * \param t Unclamped interpolation parameter.
	 * \return The angle in radians relative to the same origin as start.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T lerp_angle(T start, T end, T t) noexcept
	{
		return _internal::support::fp::deterministic_result(start + (ext::delta_angle(start, end) * t), start, end, t);
	}

	/**
	 * \}
	 */

} // namespace ccm::ext

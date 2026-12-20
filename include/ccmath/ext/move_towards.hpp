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
 * \file ccmath/ext/move_towards.hpp
 * \ingroup ext
 * \brief Motion toward a target with a bounded step.
 */

#pragma once

#include "../__internal/support/fp/range_result.hpp"
#include "../math/basic/fabs.hpp"

#include <type_traits>

namespace ccm::ext
{
	/**
	 * \addtogroup ext
	 * \{
	 */

	/**
	 * \brief Moves a value toward a target without overshooting it.
	 * \tparam T Floating-point type of the arguments and result.
	 * \param current Starting value.
	 * \param target Target value.
	 * \param max_delta Maximum nonnegative change.
	 * \return The target if it is within reach or the value after one full step.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T move_towards(T current, T target, T max_delta) noexcept
	{
		const T delta = target - current;

		if (ccm::abs(delta) <= max_delta)
		{
			return target;
		}

		return _internal::support::fp::deterministic_result(current + ((delta > T{0}) ? max_delta : -max_delta), current, target, max_delta);
	}

	/**
	 * \}
	 */

} // namespace ccm::ext

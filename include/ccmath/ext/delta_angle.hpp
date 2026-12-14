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
 * \file ccmath/ext/delta_angle.hpp
 * \ingroup ext
 * \brief Shortest signed angular distance in radians.
 */

#pragma once

#include "ccmath/ext/repeat.hpp"
#include "ccmath/math/numbers.hpp"

#include <type_traits>

namespace ccm::ext
{
	/**
	 * \addtogroup ext
	 * \{
	 */

	/**
	 * \brief Finds the shortest rotation from one angle to another.
	 * \tparam T Floating-point type of the arguments and result.
	 * \param current Starting angle in radians.
	 * \param target Target angle in radians.
	 * \return The signed rotation in radians, with a positive half turn for an exact tie.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T delta_angle(T current, T target) noexcept
	{
		const T two_pi = T(2) * numbers::pi_v<T>;

		T delta = ext::repeat(target - current, two_pi);

		if (delta > numbers::pi_v<T>)
		{
			delta -= two_pi;
		}

		return delta;
	}

	/**
	 * \}
	 */

} // namespace ccm::ext

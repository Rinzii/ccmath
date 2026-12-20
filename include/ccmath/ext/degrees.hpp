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
 * \file ccmath/ext/degrees.hpp
 * \ingroup ext
 * \brief Conversion from radians to degrees.
 */

#pragma once

#include "../__internal/support/fp/range_result.hpp"
#include "../math/numbers.hpp"

#include <type_traits>

namespace ccm::ext
{
	/**
	 * \addtogroup ext
	 * \{
	 */

	/**
	 * \brief Converts an angle from radians to degrees.
	 * \tparam T Floating-point type of the angle.
	 * \param radians Angle in radians.
	 * \return The equivalent angle in degrees.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T degrees(T radians) noexcept
	{
		if (_internal::support::fp::is_deterministic_nan(radians))
		{
			return _internal::support::fp::nan_from_inputs(radians);
		}

		return (static_cast<T>(180) * radians) / numbers::pi_v<T>;
	}

	/**
	 * \}
	 */

} // namespace ccm::ext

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
 * \file ccmath/ext/fract.hpp
 * \ingroup ext
 * \brief Fractional parts relative to the floor.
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

	/**
	 * \brief Subtracts the floor of a number from the number itself.
	 * \tparam T Floating-point type of the value and result.
	 * \param x Value to split.
	 * \return The difference between x and its floor.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T fract(T x) noexcept
	{
		return _internal::support::fp::deterministic_result(x - ccm::floor(x), x);
	}

	/**
	 * \}
	 */

} // namespace ccm::ext

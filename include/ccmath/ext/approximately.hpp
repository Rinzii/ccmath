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
 * \file ccmath/ext/approximately.hpp
 * \ingroup ext
 * \brief Floating-point comparison with an absolute tolerance.
 */

#pragma once

#include "ccmath/math/basic/fabs.hpp"

#include <type_traits>

namespace ccm::ext
{
	/**
	 * \addtogroup ext
	 * \{
	 */

	/**
	 * \brief Compares two values within an absolute tolerance.
	 * \tparam T Floating-point type of the values and tolerance.
	 * \param lhs First value.
	 * \param rhs Second value.
	 * \param epsilon Maximum absolute difference.
	 * \return True if the absolute difference is at most epsilon.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr bool approximately(T lhs, T rhs, T epsilon) noexcept
	{
		return ccm::abs(lhs - rhs) <= epsilon;
	}

	/**
	 * \}
	 */

} // namespace ccm::ext

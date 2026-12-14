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
 * \file ccmath/ext/inverse_lerp.hpp
 * \ingroup ext
 * \brief Inverse linear interpolation.
 */

#pragma once

#include "ccmath/ext/unlerp.hpp"

#include <type_traits>

namespace ccm::ext
{
	/**
	 * \addtogroup ext
	 * \{
	 */

	/**
	 * \brief Computes the interpolation parameter with ccm::ext::unlerp.
	 * \tparam T Floating-point type of the arguments and result.
	 * \param start First endpoint.
	 * \param end Second endpoint.
	 * \param value Value to locate.
	 * \return The unclamped parameter or zero for an interval of zero length.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T inverse_lerp(T start, T end, T value) noexcept
	{
		return ext::unlerp(start, end, value);
	}

	/**
	 * \}
	 */

} // namespace ccm::ext

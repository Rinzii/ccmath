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
 * \file ccmath/ext/rcp.hpp
 * \ingroup ext
 * \brief Floating-point reciprocals.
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
	 * \brief Computes the reciprocal by floating-point division.
	 * \tparam T Floating-point type of the divisor and result.
	 * \param x Divisor.
	 * \return One divided by x.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T rcp(T x) noexcept
	{
		if (_internal::support::fp::is_deterministic_nan(x))
		{
			return _internal::support::fp::nan_from_inputs(x);
		}

		return static_cast<T>(1) / x;
	}

	/**
	 * \}
	 */

} // namespace ccm::ext

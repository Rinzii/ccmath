/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * This library is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

/**
 * \file ccmath/ext/lerp_smooth.hpp
 * \ingroup ext
 * \brief Exponential smoothing with a specified half-life.
 */

#pragma once

#include "../__internal/support/fp/range_result.hpp"
#include "../math/expo/exp2.hpp"

namespace ccm::ext
{
	/**
	 * \addtogroup ext
	 * \{
	 */

	/**
	 * \brief Moves a value toward a target by exponential decay.
	 * \tparam T Arithmetic type of the arguments and result.
	 * \param a Starting value.
	 * \param b Target value.
	 * \param t Elapsed time.
	 * \param h Positive half-life in the same units as t.
	 * \return The value after t units of time.
	 */
	template <typename T>
	constexpr T lerp_smooth(T a, T b, T t, T h)
	{
		// ReSharper disable once CppRedundantParentheses
		return _internal::support::fp::deterministic_result<T>(b + ((a - b) * ccm::exp2<T>(-t / h)), a, b, t, h);
	}

	/**
	 * \}
	 */

} // namespace ccm::ext

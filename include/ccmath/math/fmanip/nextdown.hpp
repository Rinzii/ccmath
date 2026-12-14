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
 * \file ccmath/math/fmanip/nextdown.hpp
 * \ingroup fmanip
 * \brief Adjacent floating-point values toward negative infinity.
 */

#pragma once

#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/math/fmanip/__nextafter/kernel.hpp"
#include "ccmath/math/fmanip/__nextafter/policy.hpp"

#include <limits>
#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup fmanip
	 * \{
	 */

	/**
	 * \brief Steps toward negative infinity.
	 * \tparam T Floating-point type of the argument and result.
	 * \param x Starting value.
	 * \return The greatest value of type T less than x. Negative infinity is unchanged.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T nextdown(T x) noexcept
	{
		if (_internal::support::is_constant_evaluated())
		{
			return _internal::gen::nextafter_gen(x, -std::numeric_limits<T>::infinity());
		}

		return _internal::rt::nextafter_rt(x, -std::numeric_limits<T>::infinity());
	}

	/**
	 * \brief Converts an integer to double and steps toward negative infinity.
	 * \tparam Integer Integer type of the input.
	 * \param x Starting value.
	 * \return The greatest double less than the converted value.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double nextdown(Integer x) noexcept
	{
		return nextdown(static_cast<double>(x));
	}

	/**
	 * \brief Single-precision form of ccm::nextdown.
	 * \param x Starting value.
	 * \return The greatest float less than x. Negative infinity is unchanged.
	 */
	constexpr float nextdownf(float x) noexcept
	{
		return ccm::nextdown<float>(x);
	}

	/**
	 * \brief Long double form of ccm::nextdown.
	 * \param x Starting value.
	 * \return The greatest long double less than x. Negative infinity is unchanged.
	 */
	constexpr long double nextdownl(long double x) noexcept
	{
		return ccm::nextdown<long double>(x);
	}

	/**
	 * \}
	 */

} // namespace ccm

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
 * \file ccmath/math/misc/erfc.hpp
 * \ingroup misc
 * \brief The complementary error function.
 */
#pragma once

#include "../../__internal/math/misc/erf_impl.hpp"

#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup misc
	 * \{
	 */

	/**
	 * \brief Evaluates the complementary error function directly in its positive tail.
	 * \param x Argument of the complementary error function.
	 * \return The integral of 2 exp(-t*t) / sqrt(pi) from x to infinity.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T erfc(T x) noexcept
	{
		return _internal::impl::gaussian::evaluate<true>(x);
	}

	/**
	 * \brief Evaluates the complementary error function after conversion to double.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double erfc(Integer x) noexcept
	{
		return ccm::erfc(static_cast<double>(x));
	}

	/**
	 * \brief Single-precision form of ccm::erfc.
	 */
	constexpr float erfcf(float x) noexcept
	{
		return ccm::erfc(x);
	}

	/**
	 * \brief Long double form of ccm::erfc.
	 */
	constexpr long double erfcl(long double x) noexcept
	{
		return ccm::erfc(x);
	}

	/**
	 * \}
	 */

} // namespace ccm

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
 * \file ccmath/math/misc/erf.hpp
 * \ingroup misc
 * \brief The error function.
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
	 * \brief Evaluates the error function.
	 * \param x Argument of the error function.
	 * \return The signed integral of 2 exp(-t*t) / sqrt(pi) from zero to x.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T erf(T x) noexcept
	{
		return _internal::impl::gaussian::evaluate<false>(x);
	}

	/**
	 * \brief Evaluates the error function after conversion to double.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double erf(Integer x) noexcept
	{
		return ccm::erf(static_cast<double>(x));
	}

	/**
	 * \brief Single-precision form of ccm::erf.
	 */
	constexpr float erff(float x) noexcept
	{
		return ccm::erf(x);
	}

	/**
	 * \brief Long double form of ccm::erf.
	 */
	constexpr long double erfl(long double x) noexcept
	{
		return ccm::erf(x);
	}

	/**
	 * \}
	 */

} // namespace ccm
